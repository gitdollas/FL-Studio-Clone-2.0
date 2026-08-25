#pragma once

#include <juce_core/juce_core.h>

#include "Model.h"

class AudioEngine;

struct ProjectIO
{
    struct Result
    {
        juce::String error;
        juce::String warning;
    };

    static Result saveProject (const Project& project, const juce::File& file);
    static Result loadProject (Project& project, AudioEngine& engine, const juce::File& file);
};
