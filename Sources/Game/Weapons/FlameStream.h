#pragma once

#include "box3d/box3d.h"
#include "o2/Assets/Types/ActorAsset.h"
#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Render/Meshes/Mesh.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Scene/Component.h"

using namespace o2;

class Castle;

// The fire of a flamethrower as it flies: drops of burning fuel thrown from the nozzle fall under the gravity and
// only what they reach burns. The drops are not seen: a jet of tube shells - a hot core, a body and a skin of ragged
// tongues - is drawn around their way, widening and cooling to its front; where a drop hits it sticks for a moment as
// a cone of flame licking the surface, sets the pieces it touches on fire and gives what it hits a little push
class FlameStream: public Component
{
public:
    AssetRef<BinaryAsset> vertexShader;   // Tornado.vsh: the normal carries the noise point @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> fragmentShader; // Flame.fsh @SERIALIZABLE @EDITOR_PROPERTY

    float rate = 60.0f;          // Drops a second while it pours @SERIALIZABLE @EDITOR_PROPERTY
    float gravityScale = 0.45f;  // Share of the gravity the drops fall with @SERIALIZABLE @EDITOR_PROPERTY
    float spread = 3.0f;         // Degrees the drops stray from the nozzle's line @SERIALIZABLE @EDITOR_PROPERTY
    float startSize = 50.0f;     // Width of a tongue at the nozzle ... @SERIALIZABLE @EDITOR_PROPERTY
    float endSize = 340.0f;      // ... and at the end of its way @SERIALIZABLE @EDITOR_PROPERTY
    float stickTime = 0.4f;      // Seconds a drop burns where it hit @SERIALIZABLE @EDITOR_PROPERTY
    float contactRadius = 45.0f; // Flammable pieces this close to where a drop hits catch fire @SERIALIZABLE @EDITOR_PROPERTY
    float push = 0.15f;          // Kilograms of fuel in a drop: it pushes what it hits by its momentum @SERIALIZABLE @EDITOR_PROPERTY
    float heatTime = 0.1f;       // Seconds between the scorches where the drops hit @SERIALIZABLE @EDITOR_PROPERTY
    float heatRadius = 60.0f;    // ... their radius ... @SERIALIZABLE @EDITOR_PROPERTY
    float heatDamage = 0.22f;    // ... and damage @SERIALIZABLE @EDITOR_PROPERTY
    float splashTime = 0.12f;    // Seconds between the splashes of fire where drops hit @SERIALIZABLE @EDITOR_PROPERTY
    int   maxDrops = 160;        // @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Pours for this frame: drops leave the nozzle at the velocity and fly up to the range; the castle burns where
    // they reach. Called every frame while the finger is down
    void Pour(const Vec3F& nozzle, const Vec3F& velocity, float range, const Ref<Castle>& castle, float scale);

    // Stops pouring; the drops in the air fly on
    void Stop();

    // Sets the effect played where the drops hit
    void SetSplash(const AssetRef<ActorAsset>& effect);

    // Returns the gravity the drops fall with, world units a second squared
    float GetGravity() const;

    // Returns true while drops fly or burn
    bool IsBurning() const;

    // Returns the farthest point the fire reaches now: where the last drops hit or the end of the stream
    const Vec3F& GetFront() const;

    SceneDrawableCategory GetSceneDrawableCategory() const override;
    bool Get3DDrawableBounds(AABB& bounds) override;
    bool Is3DDrawableTransparent() const override;

    SERIALIZABLE(FlameStream);
    CLONEABLE_REF(FlameStream);

private:
    struct Drop
    {
        Vec3F position;
        Vec3F velocity;
        float travelled = 0.0f;
        float range = 1000.0f;
        float stuck = -1.0f; // Seconds it has burned where it hit; below zero while it flies
        float seed = 0.0f;
        float size = 20.0f;
        float heat = 1.0f;
        float born = 0.0f; // When it left the nozzle: the noise of the jet rides with it
        int   burst = 0;   // The pouring it is of: the jet breaks between two

        bool operator==(const Drop& other) const { return false; }
    };

private:
    Vector<Drop>     mDrops;
    bool             mPouring = false;
    bool             mPouredNow = false;
    int              mBurst = 0;
    Vec3F            mNozzle;
    Vec3F            mVelocity;
    float            mRange = 1000.0f;
    float            mScale = 1.0f;
    float            mEmit = 0.0f;
    float            mHeat = 0.0f;
    float            mSplash = 0.0f;
    float            mTime = 0.0f;
    Vec3F            mFront;
    bool             mHitThisWhile = false;
    Vec3F            mLastHit;
    WeakRef<Castle>  mCastle;
    AssetRef<ActorAsset> mSplashEffect;

    Ref<Mesh>                   mMesh;
    AABB                        mBounds;
    Ref<Material>               mMaterial;
    Ref<ShaderParamFloatVector> mParams;
    bool                        mMaterialFailed = false;

private:
    void OnUpdate(float dt) override;
    void OnDraw() override;

    void Emit(float dt);
    void Fly(Drop& drop, float dt);
    void Hit(Drop& drop, const Vec3F& point, const Vec3F& normal, b3ShapeId shape);
    bool EnsureMaterial();
    void Rebuild();
    void AddJet(const Vector<Vec3F>& points, const Vector<Vec3F>& looks, const Vec3F& eye, UInt& vertex, UInt& index,
                Vec3F& low, Vec3F& high);
    void AddTongue(const Drop& drop, const Vec3F& eye, UInt& vertex, UInt& index, Vec3F& low, Vec3F& high);
    void AddRing(const Vec3F& center, const Vec3F& normal, const Vec3F& binormal, const Vec3F& tangent, float radius,
                 int segments, float shell, float heat, float along, float mark, float phase, const Vec3F& eye,
                 UInt& vertex, Vec3F& low, Vec3F& high);
    void JoinRings(UInt first, int rings, int segments, UInt& index);

    REF_COUNTERABLE_IMPL(Component);
};
// --- META ---

CLASS_BASES_META(FlameStream)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(FlameStream)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(vertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fragmentShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(60.0f).NAME(rate);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.45f).NAME(gravityScale);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3.0f).NAME(spread);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(50.0f).NAME(startSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(340.0f).NAME(endSize);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.4f).NAME(stickTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(45.0f).NAME(contactRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.15f).NAME(push);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.1f).NAME(heatTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(60.0f).NAME(heatRadius);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.22f).NAME(heatDamage);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.12f).NAME(splashTime);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(160).NAME(maxDrops);
    FIELD().PRIVATE().NAME(mDrops);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPouring);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mPouredNow);
    FIELD().PRIVATE().DEFAULT_VALUE(0).NAME(mBurst);
    FIELD().PRIVATE().NAME(mNozzle);
    FIELD().PRIVATE().NAME(mVelocity);
    FIELD().PRIVATE().DEFAULT_VALUE(1000.0f).NAME(mRange);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mScale);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mEmit);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mHeat);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mSplash);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTime);
    FIELD().PRIVATE().NAME(mFront);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mHitThisWhile);
    FIELD().PRIVATE().NAME(mLastHit);
    FIELD().PRIVATE().NAME(mCastle);
    FIELD().PRIVATE().NAME(mSplashEffect);
    FIELD().PRIVATE().NAME(mMesh);
    FIELD().PRIVATE().NAME(mBounds);
    FIELD().PRIVATE().NAME(mMaterial);
    FIELD().PRIVATE().NAME(mParams);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mMaterialFailed);
}
END_META;
CLASS_METHODS_META(FlameStream)
{

    FUNCTION().PUBLIC().SIGNATURE(void, Pour, const Vec3F&, const Vec3F&, float, const Ref<Castle>&, float);
    FUNCTION().PUBLIC().SIGNATURE(void, Stop);
    FUNCTION().PUBLIC().SIGNATURE(void, SetSplash, const AssetRef<ActorAsset>&);
    FUNCTION().PUBLIC().SIGNATURE(float, GetGravity);
    FUNCTION().PUBLIC().SIGNATURE(bool, IsBurning);
    FUNCTION().PUBLIC().SIGNATURE(const Vec3F&, GetFront);
    FUNCTION().PUBLIC().SIGNATURE(SceneDrawableCategory, GetSceneDrawableCategory);
    FUNCTION().PUBLIC().SIGNATURE(bool, Get3DDrawableBounds, AABB&);
    FUNCTION().PUBLIC().SIGNATURE(bool, Is3DDrawableTransparent);
    FUNCTION().PRIVATE().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, OnDraw);
    FUNCTION().PRIVATE().SIGNATURE(void, Emit, float);
    FUNCTION().PRIVATE().SIGNATURE(void, Fly, Drop&, float);
    FUNCTION().PRIVATE().SIGNATURE(void, Hit, Drop&, const Vec3F&, const Vec3F&, b3ShapeId);
    FUNCTION().PRIVATE().SIGNATURE(bool, EnsureMaterial);
    FUNCTION().PRIVATE().SIGNATURE(void, Rebuild);
    FUNCTION().PRIVATE().SIGNATURE(void, AddJet, const Vector<Vec3F>&, const Vector<Vec3F>&, const Vec3F&, UInt&, UInt&, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, AddTongue, const Drop&, const Vec3F&, UInt&, UInt&, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, AddRing, const Vec3F&, const Vec3F&, const Vec3F&, const Vec3F&, float, int, float, float, float, float, float, const Vec3F&, UInt&, Vec3F&, Vec3F&);
    FUNCTION().PRIVATE().SIGNATURE(void, JoinRings, UInt, int, int, UInt&);
}
END_META;
// --- END META ---
