// AudioDevice (host/audio_device.h) on Linux.
#pragma once
#include "host/waiting.h"
#include "linux/desktop.h"
#include <chrono>
#include <cstdint>
#include <span>
#include <vector>

class AudioDevice {
public:
    unsigned fields=0,dry=0,waits=0; // Fields queued; fields that found the device empty; sleeps while it was full.
    AudioDevice(unsigned rate,unsigned channels,unsigned queue_frames):sound_(rate,channels),channels_(channels),queue_frames_(queue_frames) {}
    unsigned queuedFrames() {return sound_.queuedFrames();}
    // Silence up to `frames` queued: at the start, and after fast forward, which writes nothing.
    void fillTo(unsigned frames) {
        const unsigned queued=queuedFrames();
        if(queued<frames)write(std::vector<std::int16_t>(std::size_t(frames-queued)*channels_));
    }
    // Queues one field of interleaved samples; blocks while the device holds more than its queue.
    void write(std::span<const std::int16_t> samples) {
        if(samples.size()<channels_)return;
        unsigned queued=queuedFrames();
        // A device that went away (its sound server ended) empties nothing: the game goes on without waiting for it.
        const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(200);
        for(;queued>queue_frames_ && std::chrono::steady_clock::now()<until;queued=queuedFrames()) {sleepMs(1);++waits;}
        if(queued>queue_frames_)sound_.clear();
        if(fields && !queued)++dry;
        sound_.write(samples);++fields;
    }
private:
    desktop::Sound sound_;unsigned channels_,queue_frames_;
};
