cmake_minimum_required(VERSION 3.20)
project(BotController VERSION 0.10.2 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_subdirectory(src/core/cs2_sdk)

cs2_sdk_add_plugin(${PROJECT_NAME}
    SOURCES
        src/plugin.cpp
        src/core/interfaces.cpp
        src/features/weapons/WeaponLocker.cpp
        src/features/weapons/WeaponLockerState.cpp
        src/features/controller/BotController.cpp
        src/features/controller/BotControllerState.cpp
        src/features/buy/BuyController.cpp
        src/features/buy/BuyControllerState.cpp
        src/features/recorder/InputInjector.cpp
        src/features/recorder/CommandHistory.cpp
        src/features/recorder/PawnBinding.cpp
        src/features/recorder/MotionRecorder.cpp
        src/features/voice/VoiceSender.cpp
        src/features/profile/BotProfile.cpp
        src/core/offsets.cpp
        src/core/entity/ccsbot_slot.cpp
        src/bridge/dispatch.cpp
        src/core/commands.cpp
        src/bridge/exports.cpp
    INCLUDE_DIRS
        src/core/entity
        src/bridge
        src/features/weapons
        src/features/controller
        src/features/buy
        src/features/recorder
        src/features/voice
        src/features/profile
    RESOURCES
        gamedata.json
        config.json
)
