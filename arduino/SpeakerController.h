#pragma once

#include <Arduino.h> 
#include <DFRobotDFPlayerMini.h>
#include "common_utils.h"

namespace Speaker {

    enum SpeakerState {
        IDLE,
        PLAYING,
        PAUSED,
        WAITING,
        UNKNOWN
    };
    extern int currentTrack;
    extern int targetPlayCount;
    extern int completedPlayCount;
    extern DFRobotDFPlayerMini player;

    extern SpeakerState currentState;
    extern SpeakerState prevState;

    bool init(Stream& serial);
    void resetState();

    int setTrack(int trackNumber);
    void setTargetPlayCount(int count);
    bool playTrack();
    void startPlayback();
    void startPlaybackWithTrack(int track, int targetPlayCount = 1);

    bool isPlaying();
    void pauseTrack();
    void resumeTrack();

    int selectNextTrack();
    int selectPrevTrack();

    void setVolume(int vol);
    int getVolume();

    void playbackShuffle(int playCount);
    void playbackSingleLoop(int playCount);
    void playbackSequence(int playCount);

    SpeakerState updateSpeakerState();
    const char* speakerStateToString(SpeakerState state);
}