#pragma once

#include "MotionRecorder.h"

#include <algorithm>

namespace cs2bc::motion_recorder {
inline void RecordingClip::Append(const ReplayTick& tick,
                                  const ReplayCommandFrameData& command,
                                  std::span<const SubtickMove> moves,
                                  const std::string& history)
{
    ticks.push_back(tick);
    commands.push_back(command);
    subs.insert(subs.end(), moves.begin(), moves.end());
    const auto size = static_cast<uint32_t>(history.size());
    for (unsigned shift = 0; shift < 32; shift += 8)
        inputHistory.push_back(static_cast<uint8_t>(size >> shift));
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

    static void IndexNext(const RecordingClip& clip, std::vector<Offset>& offsets)
    {
        if (clip.ticks.size() % IndexStride == 0) offsets.push_back({ clip.subs.size(), clip.inputHistory.size() });
    }

    std::shared_ptr<RecordingClip> WindowTail(size_t count, std::vector<Offset>* offsets = nullptr) const
    {
        auto clip = std::make_shared<RecordingClip>();
        for (size_t i = window.size() - std::min(count, window.size()); i < window.size(); ++i)
        {
            const auto& frame = window[(head + i) % window.size()];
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
