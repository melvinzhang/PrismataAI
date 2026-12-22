#pragma once

// The game has no sounds yet, so these do nothing.

#include <string>

namespace sf
{

class SoundBuffer
{
public:
    bool loadFromFile(const std::string &) { return true; }
};

class Sound
{
public:
    explicit Sound(const SoundBuffer &) { }
    void setVolume(float) { }
    void play() { }
};

}
