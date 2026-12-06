#pragma once

#include "MotionRecorder.h"

#include <algorithm>
#include <array>
#include <type_traits>

namespace cs2bc::motion_recorder {
inline std::array<uint8_t, 4> HistoryLengthPrefix(size_t length)
{
    return { static_cast<uint8_t>(length), static_cast<uint8_t>(length >> 8),
             static_cast<uint8_t>(length >> 16), static_cast<uint8_t>(length >> 24) };
}

inline void RecordingClip::Append(const ReplayTick& tick,
                                  const ReplayCommandFrameData& command,
                                  std::span<const SubtickMove> moves,
                                  const std::string& history)
{
    ticks.push_back(tick);
    commands.push_back(command);
    subs.insert(subs.end(), moves.begin(), moves.end());
    const auto prefix = HistoryLengthPrefix(history.size());
    inputHistory.insert(inputHistory.end(), prefix.begin(), prefix.end());
    inputHistory.insert(inputHistory.end(), history.begin(), history.end());
}

// The slot lock protects completed frames.
struct RecordingBuffer
{
    struct Frame
    {
        ReplayTick tick;
        ReplayCommandFrameData command;
        std::vector<SubtickMove> moves;
        std::string history;
    };
    struct Offset
    {
        size_t subs, history;
    };
    static constexpr size_t IndexStride = 64;
    std::shared_ptr<RecordingClip> linear = std::make_shared<RecordingClip>();
    std::vector<Offset> index;
    std::vector<Frame> window;
    size_t head = 0;
    RecordStart mode = RecordStart::Normal;
    int limit = 0;

    size_t FrameCount() const { return mode == RecordStart::KeepLast ? window.size() : linear->ticks.size(); }

    size_t SubtickCount() const
    {
        if (mode != RecordStart::KeepLast) return linear->subs.size();
        size_t count = 0;
        for (const auto& frame : window) count += frame.moves.size();
        return count;
    }

    size_t HistorySize() const
    {
        if (mode != RecordStart::KeepLast) return linear->inputHistory.size();
        size_t bytes = window.size() * sizeof(uint32_t);
        for (const auto& frame : window) bytes += frame.history.size();
        return bytes;
    }

    const Frame& WindowFrame(size_t index) const { return window[(head + index) % window.size()]; }

    template <class T> size_t CopyRange(std::vector<T> RecordingClip::* member, size_t start, std::span<T> out) const
    {
        size_t written = 0;
        const auto copyChunk = [&](const auto& chunk) {
            if (start >= chunk.size())
            {
                start -= chunk.size();
                return;
            }
            const size_t n = std::min(chunk.size() - start, out.size() - written);
            std::copy_n(chunk.data() + start, n, out.data() + written);
            written += n;
            start = 0;
        };
        if (out.empty()) return 0;
        if (mode != RecordStart::KeepLast)
        {
            copyChunk((*linear).*member);
        }
        else if constexpr (std::is_same_v<T, ReplayTick> || std::is_same_v<T, ReplayCommandFrameData>)
        {
            for (size_t i = start; i < window.size() && written < out.size(); ++i)
            {
                if constexpr (std::is_same_v<T, ReplayTick>) out[written++] = WindowFrame(i).tick;
                else out[written++] = WindowFrame(i).command;
            }
        }
        else
        {
            for (size_t i = 0; i < window.size() && written < out.size(); ++i)
            {
                const auto& frame = WindowFrame(i);
                if constexpr (std::is_same_v<T, SubtickMove>) copyChunk(frame.moves);
                else
                {
                    static_assert(std::is_same_v<T, uint8_t>);
                    copyChunk(HistoryLengthPrefix(frame.history.size()));
                    copyChunk(frame.history);
                }
            }
        }
        return written;
    }

    static void IndexNext(const RecordingClip& clip, std::vector<Offset>& offsets)
    {
        if (clip.ticks.size() % IndexStride == 0) offsets.push_back({ clip.subs.size(), clip.inputHistory.size() });
    }

    std::shared_ptr<RecordingClip> WindowTail(size_t count, std::vector<Offset>* offsets = nullptr) const
    {
        auto clip = std::make_shared<RecordingClip>();
        for (size_t i = window.size() - std::min(count, window.size()); i < window.size(); ++i)
        {
            const auto& frame = WindowFrame(i);
            if (offsets) IndexNext(*clip, *offsets);
            clip->Append(frame.tick, frame.command, frame.moves, frame.history);
        }
        return clip;
    }

    bool Start(RecordStart start, int frames, bool active)
    {
        if (start == RecordStart::FromBuffer)
        {
            if (!active || mode != RecordStart::KeepLast || frames <= 0) return false;
            std::vector<Offset> offsets;
            linear = WindowTail(frames, &offsets);
            index.swap(offsets);
            ResetWindow();
            return true;
        }
        if (start != RecordStart::Normal && start != RecordStart::KeepLast && start != RecordStart::StopAfter) return false;
        if ((start == RecordStart::Normal ? frames != 0 : frames <= 0) ||
            (active && (mode != RecordStart::Normal || start != RecordStart::Normal)))
            return false;
        linear = std::make_shared<RecordingClip>();
        index.clear();
        mode = start;
        limit = frames;
        return true;
    }

    void ResetWindow()
    {
        std::vector<Frame>().swap(window);
        head = 0;
        mode = RecordStart::Normal;
        limit = 0;
    }

    // True marks the final fixed-length frame.
    bool Append(const ReplayTick& tick, const ReplayCommandFrameData& command, std::vector<SubtickMove>& moves, std::string& history)
    {
        if (mode == RecordStart::KeepLast)
        {
            const bool full = window.size() == static_cast<size_t>(limit);
            Frame& frame = full ? window[head] : window.emplace_back();
            if (full) head = (head + 1) % window.size();
            frame.tick = tick;
            frame.command = command;
            frame.moves.swap(moves);
            frame.history.swap(history);
            return false;
        }
        IndexNext(*linear, index);
        linear->Append(tick, command, moves, history);
        return mode == RecordStart::StopAfter && linear->ticks.size() == static_cast<size_t>(limit);
    }

    std::shared_ptr<const RecordingClip> Snapshot(size_t frames, bool active) const
    {
        if (mode == RecordStart::KeepLast) return window.empty() ? nullptr : WindowTail(frames ? frames : window.size());
        const auto& src = *linear;
        if (src.ticks.empty()) return {};
        if (!frames || frames >= src.ticks.size()) return active ? std::make_shared<RecordingClip>(src) : linear;
        const size_t first = src.ticks.size() - frames;
        const size_t block = first / IndexStride;
        auto [subs, history] = index[block];
        for (size_t i = block * IndexStride; i < first; ++i)
        {
            uint32_t size = 0;
            for (unsigned shift = 0; shift < 32; shift += 8)
                size |= uint32_t{ src.inputHistory[history++] } << shift;
            history += size;
            subs += src.ticks[i].numSubtick;
        }
        return std::make_shared<RecordingClip>(RecordingClip{ { src.ticks.begin() + first, src.ticks.end() },
                                                              { src.subs.begin() + subs, src.subs.end() },
                                                              { src.commands.begin() + first, src.commands.end() },
                                                              { src.inputHistory.begin() + history, src.inputHistory.end() } });
    }
};
} // namespace cs2bc::motion_recorder
