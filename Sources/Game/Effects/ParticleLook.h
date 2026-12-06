#pragma once

#include "o2/Scene/Component.h"

using namespace o2;

// How the particles of the emitter on the same actor are drawn by the SoftParticlesPass: blending, a
// flipbook sheet, the fade near the surfaces they cross, stretching along the flight. An emitter without
// it is drawn alpha blended with the default softness
class ParticleLook: public Component
{
public:
    bool  additive = false;   // Adds its light to the frame instead of covering it: fire, sparks, flashes @SERIALIZABLE @EDITOR_PROPERTY
    int   columns = 1;        // Frames of the flipbook in a row of the image @SERIALIZABLE @EDITOR_PROPERTY
    int   rows = 1;           // Rows of frames, played from the top left one @SERIALIZABLE @EDITOR_PROPERTY
    float frameRate = 0.0f;   // Frames a second; zero plays the whole sheet once over the life of a particle, below zero keeps one frame @SERIALIZABLE @EDITOR_PROPERTY
    bool  randomFrame = true; // Each particle starts at a frame of its own @SERIALIZABLE @EDITOR_PROPERTY
    bool  randomFlip = true;  // Each particle is mirrored or not, so the same frames look different @SERIALIZABLE @EDITOR_PROPERTY
    float softness = 40.0f;   // Depth over which a particle fades into the surface it crosses, world units @SERIALIZABLE @EDITOR_PROPERTY
    float stretch = 0.0f;     // Lengthens a particle along its flight by this many seconds of its speed @SERIALIZABLE @EDITOR_PROPERTY
    float brightness = 1.0f;  // Multiplies the color; above one the hot parts glow through the bloom @SERIALIZABLE @EDITOR_PROPERTY
    float nearFade = 120.0f;  // A particle closer to the camera than this fades out, world units @SERIALIZABLE @EDITOR_PROPERTY
    float depthBias = 0.0f;   // Counts the particles this much nearer to the camera: flames born inside a burning plank show on its face @SERIALIZABLE @EDITOR_PROPERTY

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
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(40.0f).NAME(softness);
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
