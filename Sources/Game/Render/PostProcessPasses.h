#pragma once

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Pipeline/RenderPass.h"
#include "o2/Render/Resources/TextureRef.h"

using namespace o2;

// Opens the frame of the post effects: the passes after it draw into a texture of its own instead of the
// camera's target, the backdrop picture is laid in it first. PostProcessPass closes it
class PostProcessBeginPass: public RenderPass
{
public:
    AssetRef<ImageAsset> backdrop; // Picture filling the frame behind the scene, cropped to cover it @SERIALIZABLE @EDITOR_PROPERTY
    Color4 fillColor = Color4(120, 190, 240, 255); // Fill under the backdrop @SERIALIZABLE @EDITOR_PROPERTY
    bool   flipBackdrop = false; // Lays the backdrop upside down @SERIALIZABLE @EDITOR_PROPERTY

public:
    PostProcessBeginPass();

    // Copies settings only, the clone makes its own texture
    PostProcessBeginPass(const PostProcessBeginPass& other);

    void Execute(RenderPassContext& context) override;

    // Returns the texture the frame is drawn into, when it is open
    TextureRef TakeFrame();

    SERIALIZABLE(PostProcessBeginPass);
    CLONEABLE_REF(PostProcessBeginPass);

protected:
    TextureRef mFrame;
    Vec2I      mSize;
    Ref<Mesh>  mQuad;
    bool       mOpen = false;
};

// Closes the frame of the post effects and draws it to the camera's target: the hot parts - fire,
// explosions, sparks - glow over their surroundings, the colors are graded
class PostProcessPass: public RenderPass
{
public:
    float  bloomThreshold = 0.55f; // How hot a color starts to glow @SERIALIZABLE @EDITOR_PROPERTY
    float  bloomSoftness = 0.5f;   // Range of the start of the glow @SERIALIZABLE @EDITOR_PROPERTY
    float  bloomIntensity = 1.1f;  // @SERIALIZABLE @EDITOR_PROPERTY
    float  bloomScale = 4.0f;      // The glow is blurred in a texture this many times smaller @SERIALIZABLE @EDITOR_PROPERTY
    Color4 bloomTint = Color4(255, 214, 160, 255); // @SERIALIZABLE @EDITOR_PROPERTY
    float  saturation = 1.12f;     // @SERIALIZABLE @EDITOR_PROPERTY
    float  contrast = 1.06f;       // @SERIALIZABLE @EDITOR_PROPERTY
    float  brightness = 0.0f;      // @SERIALIZABLE @EDITOR_PROPERTY
    Color4 shadowTint = Color4(236, 242, 255, 255);    // Shades of the dark colors @SERIALIZABLE @EDITOR_PROPERTY
    Color4 highlightTint = Color4(255, 250, 238, 255); // Shades of the light ones @SERIALIZABLE @EDITOR_PROPERTY
    float  shockStrength = 14.0f;  // How far the ring of an explosion pushes the picture, pixels of a 1000 high frame @SERIALIZABLE @EDITOR_PROPERTY
    bool   shockFlipY = false;     // Places the rings upside down @SERIALIZABLE @EDITOR_PROPERTY
    bool   flipY = true;           // Reads the textures of the frame upside down @SERIALIZABLE @EDITOR_PROPERTY
    int    debugView = 0;          // 0 graded, 1 the frame as is, 2 the glow only @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> fragmentShader; // GLSL text of all the steps @SERIALIZABLE @EDITOR_PROPERTY

public:
    PostProcessPass();

    // Copies settings only, the clone makes its own textures and materials
    PostProcessPass(const PostProcessPass& other);

    void Execute(RenderPassContext& context) override;

    SERIALIZABLE(PostProcessPass);
    CLONEABLE_REF(PostProcessPass);

protected:
    Ref<RenderPass> mBright; // Steps of the effects, each with its own material
    Ref<RenderPass> mBlurX;
    Ref<RenderPass> mBlurY;
    Ref<RenderPass> mComposite;
    Ref<Mesh>  mPlainQuad;
    TextureRef mGlowA;
    TextureRef mGlowB;
    Vec2I      mGlowSize;
    bool       mFailed = false;
    float      mLogTime = 0.0f;

protected:
    bool EnsureStages();
    void DrawPlain(const TextureRef& frame, const Vec2I& size);
    Vector<float> Shockwaves(const RenderPassContext& context, const Vec2I& frameSize) const;
};
// --- META ---

CLASS_BASES_META(PostProcessBeginPass)
{
    BASE_CLASS(RenderPass);
}
END_META;
CLASS_FIELDS_META(PostProcessBeginPass)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(backdrop);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(120, 190, 240, 255)).NAME(fillColor);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(flipBackdrop);
    FIELD().PROTECTED().NAME(mFrame);
    FIELD().PROTECTED().NAME(mSize);
    FIELD().PROTECTED().NAME(mQuad);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mOpen);
}
END_META;
CLASS_METHODS_META(PostProcessBeginPass)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().CONSTRUCTOR(const PostProcessBeginPass&);
    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
    FUNCTION().PUBLIC().SIGNATURE(TextureRef, TakeFrame);
}
END_META;

CLASS_BASES_META(PostProcessPass)
{
    BASE_CLASS(RenderPass);
}
END_META;
CLASS_FIELDS_META(PostProcessPass)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.55f).NAME(bloomThreshold);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.5f).NAME(bloomSoftness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.1f).NAME(bloomIntensity);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(4.0f).NAME(bloomScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 214, 160, 255)).NAME(bloomTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.12f).NAME(saturation);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.06f).NAME(contrast);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.0f).NAME(brightness);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(236, 242, 255, 255)).NAME(shadowTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(Color4(255, 250, 238, 255)).NAME(highlightTint);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(14.0f).NAME(shockStrength);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(shockFlipY);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(flipY);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0).NAME(debugView);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fragmentShader);
    FIELD().PROTECTED().NAME(mBright);
    FIELD().PROTECTED().NAME(mBlurX);
    FIELD().PROTECTED().NAME(mBlurY);
    FIELD().PROTECTED().NAME(mComposite);
    FIELD().PROTECTED().NAME(mPlainQuad);
    FIELD().PROTECTED().NAME(mGlowA);
    FIELD().PROTECTED().NAME(mGlowB);
    FIELD().PROTECTED().NAME(mGlowSize);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mFailed);
    FIELD().PROTECTED().DEFAULT_VALUE(0.0f).NAME(mLogTime);
}
END_META;
CLASS_METHODS_META(PostProcessPass)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().CONSTRUCTOR(const PostProcessPass&);
    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
    FUNCTION().PROTECTED().SIGNATURE(bool, EnsureStages);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawPlain, const TextureRef&, const Vec2I&);
    FUNCTION().PROTECTED().SIGNATURE(Vector<float>, Shockwaves, const RenderPassContext&, const Vec2I&);
}
END_META;
// --- END META ---
