#pragma once

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Assets/Types/ImageAsset.h"
#include "o2/Render/Resources/Shader.h"
#include "o2/Utils/Math/Color.h"
#include "o2/Utils/Math/Rect.h"
#include "o2/Utils/Math/Vector3.h"
#include "o2/Utils/Types/Containers/Vector.h"

using namespace o2;

// What the game tells the render passes of the 3D camera: the parts of the world the shadows must be
// sharp in, when the shadows have to be drawn again, and the aim mark the lighting pass lays over
// whatever is under it
namespace SceneLighting
{
    const int castlePart = 0;
    const int batteryPart = 1;

    // The mark of the aimed point, drawn by the lighting shader over the lit scene
    struct AimMark
    {
        bool   visible = false;
        Vec3F  point;                               // The aimed point
        Vec3F  direction = Vec3F(0.0f, 1.0f, 0.0f); // Where the shot comes down along, unit vector
        float  radius = 80.0f;
        float  depth = 140.0f;                      // How far along the direction the mark soaks into the scene
    };

    // Sets one of the boxes the shadow map is fitted around
    void SetFocusPart(int part, const Vec3F& min, const Vec3F& max);

    // Returns the box around all the parts; false when no part was set
    bool GetFocus(Vec3F& min, Vec3F& max);

    // Tells that something casting shadows has moved
    void MarkShadowsDirty();

    // Returns true when something has moved since the last call
    bool TakeShadowsDirty();

    // Set by the shadow pass while it draws the casters, so drawables may leave out what casts nothing
    void SetDrawingShadows(bool drawing);

    bool IsDrawingShadows();

    void SetAimMark(const AimMark& mark);

    const AimMark& GetAimMark();

    // A light of a moment or of a fire lighting what is around it; the shader fades a timed one by itself
    struct Glow
    {
        Vec3F  position;
        float  radius = 300.0f;
        Color4 color = Color4(255, 180, 90, 255);
        float  intensity = 1.0f;
        float  start = -1.0f;    // Application time it flared up at; below zero for a steady flickering one
        float  duration = 0.5f;
    };

    const int maxGlows = 4;

    // Flares a light up for a moment: an explosion, a shot
    void AddFlash(const Vec3F& position, float radius, const Color4& color, float intensity, float duration);

    // Sets the steady flickering lights of the fires, the brightest first
    void SetFireLights(const Vector<Vec3F>& points, float radius, const Color4& color, float intensity);

    // Fills the lights to draw now, the fires after the flashes; returns their number
    int CollectGlows(Glow* out, int max);

    // Water lies over everything lower than its level
    void SetWater(bool enabled, float level);
    bool GetWater(float& level);

    // 0 low, 1 medium, 2 high: the size of the frame and of the shadow map, the softness of the shadows, the
    // glow and the shading of the corners
    void SetQuality(int quality);
    int  GetQuality();
    float GetRenderScale();
    int  GetShadowMapSize();
    int  GetShadowSamples();
    bool IsBloomOn();
    bool IsOcclusionOn();

    // Compiles a shader from the text of the asset; null and a line in the log when it fails
    Ref<Shader> CompileShader(const AssetRef<BinaryAsset>& source, Shader::Type type);

    // Returns the part of its texture the image takes, in texture coordinates: the whole of it for a
    // picture of its own, a piece of the page for a picture packed into an atlas
    RectF GetTextureRect(const AssetRef<ImageAsset>& image);
}
