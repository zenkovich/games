#pragma once

#include "o2/Scene/Component.h"

using namespace o2;

// How the same actor's emitter particles are drawn by SoftParticlesPass; an emitter without it is alpha blended
class ParticleLook: public Component
{
public:
    bool  additive = false;   // Adds light instead of covering: fire, sparks, flashes @SERIALIZABLE @EDITOR_PROPERTY
    int   columns = 1;        // Frames of the flipbook in a row of the image @SERIALIZABLE @EDITOR_PROPERTY
    int   rows = 1;           // Rows of frames, played from the top left one @SERIALIZABLE @EDITOR_PROPERTY
    float frameRate = 0.0f;   // Frames a second; 0 = sheet once per life, <0 = one @SERIALIZABLE @EDITOR_PROPERTY
    bool  randomFrame = true; // Each particle starts at a frame of its own @SERIALIZABLE @EDITOR_PROPERTY
    bool  randomFlip = true;  // Random mirroring so the same frames look different @SERIALIZABLE @EDITOR_PROPERTY
    float stretch = 0.0f;     // Stretch along the flight, seconds of its speed @SERIALIZABLE @EDITOR_PROPERTY
    float brightness = 1.0f;  // Multiplies the color; above one glows through the bloom @SERIALIZABLE @EDITOR_PROPERTY
    float nearFade = 120.0f;  // Particles nearer the camera than this fade, world units @SERIALIZABLE @EDITOR_PROPERTY
    float depthBias = 0.0f;   // Treats particles this much nearer: flames in planks show @SERIALIZABLE @EDITOR_PROPERTY

public:
    SERIALIZABLE(ParticleLook);
    CLONEABLE_REF(ParticleLook);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(ParticleLook)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(ParticleLook)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(additive);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(columns);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1).NAME(rows);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(frameRate);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(randomFrame);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(randomFlip);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(stretch);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(brightness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(120.0f).NAME(nearFade);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(depthBias);
}
END_META;
CLASS_METHODS_META(ParticleLook)
{
}
END_META;
// --- END META ---
