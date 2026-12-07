#pragma once

#include "o2/Assets/Types/BinaryAsset.h"
#include "o2/Render/Pipeline/RenderPass.h"
#include "o2/Render/Resources/Material.h"
#include "o2/Utils/Math/Vertex.h"

#include <vector>

using namespace o2;

namespace o2
{
    class Component;
    class ParticlesEmitterComponent;
}

class ParticleLook;

// Draws the particles of the 3D scene into the frame of the scene, tested against its depth and graded like it, faded
// near the camera. Emitters go from the farthest to the nearest, the particles of a blended one too; a ParticleLook on
// the emitter's actor sets additive blending, a flipbook sheet and stretching
class SoftParticlesPass: public RenderPass
{
public:
    bool  sortParticles = true; // Sorts the particles of the blended emitters from far to near @SERIALIZABLE @EDITOR_PROPERTY

    AssetRef<BinaryAsset> vertexShader;   // GLSL text @SERIALIZABLE @EDITOR_PROPERTY
    AssetRef<BinaryAsset> fragmentShader; // @SERIALIZABLE @EDITOR_PROPERTY

public:
    SoftParticlesPass();

    // Copies settings only, the clone makes its own materials
    SoftParticlesPass(const SoftParticlesPass& other);

    void Execute(RenderPassContext& context) override;

    // Returns the frame of a flipbook of the count a particle of the age shows: frames a second above zero,
    // the whole sheet over the life at zero, one frame below zero; random is the particle's own 0..1
    static int PickFrame(int frames, float frameRate, bool randomFrame, float age, float lifetime, float random);

    SERIALIZABLE(SoftParticlesPass);
    CLONEABLE_REF(SoftParticlesPass);

protected:
    struct Item
    {
        Component*                 component = nullptr;
        ParticlesEmitterComponent* emitter = nullptr;
        ParticleLook*              look = nullptr;
        float                      distance = 0.0f;

        bool operator==(const Item& other) const { return false; }
    };

    Ref<Material> mSoftBlend; // Faded near the camera and graded
    Ref<Material> mSoftAdd;
    Ref<Material> mPlainBlend; // The engine's ones, when the shader is not there
    Ref<Material> mPlainAdd;
    Ref<ShaderParamFloatVector> mSoftBlendParams;
    Ref<ShaderParamFloatVector> mSoftAddParams;
    Ref<ShaderParamFloatVector> mSoftBlendGrade;
    Ref<ShaderParamFloatVector> mSoftAddGrade;
    bool mSoftFailed = false;
    bool mPlainFailed = false;
    float mLogTime = 0.0f;

    Vector<Item>              mItems;
    std::vector<Vertex>       mVertices;
    std::vector<VertexIndex>  mIndexes;
    std::vector<int>          mOrder;
    std::vector<float>        mDepths;
    Vector<float>             mValues;

protected:
    bool EnsureSoft();
    bool EnsurePlain();
    void CollectItems(const RenderPassContext& context, const Vec3F& camera);
    void DrawEmitter(const Item& item, const Ref<Material>& material, const Vec3F& camera, const Vec3F& right,
                     const Vec3F& up, const Vec3F& forward);
};
// --- META ---

CLASS_BASES_META(SoftParticlesPass)
{
    BASE_CLASS(RenderPass);
}
END_META;
CLASS_FIELDS_META(SoftParticlesPass)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(sortParticles);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(vertexShader);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(fragmentShader);
    FIELD().PROTECTED().NAME(mSoftBlend);
    FIELD().PROTECTED().NAME(mSoftAdd);
    FIELD().PROTECTED().NAME(mPlainBlend);
    FIELD().PROTECTED().NAME(mPlainAdd);
    FIELD().PROTECTED().NAME(mSoftBlendParams);
    FIELD().PROTECTED().NAME(mSoftAddParams);
    FIELD().PROTECTED().NAME(mSoftBlendGrade);
    FIELD().PROTECTED().NAME(mSoftAddGrade);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mSoftFailed);
    FIELD().PROTECTED().DEFAULT_VALUE(false).NAME(mPlainFailed);
    FIELD().PROTECTED().DEFAULT_VALUE(0.0f).NAME(mLogTime);
    FIELD().PROTECTED().NAME(mItems);
    FIELD().PROTECTED().NAME(mVertices);
    FIELD().PROTECTED().NAME(mIndexes);
    FIELD().PROTECTED().NAME(mOrder);
    FIELD().PROTECTED().NAME(mDepths);
    FIELD().PROTECTED().NAME(mValues);
}
END_META;
CLASS_METHODS_META(SoftParticlesPass)
{

    FUNCTION().PUBLIC().CONSTRUCTOR();
    FUNCTION().PUBLIC().CONSTRUCTOR(const SoftParticlesPass&);
    FUNCTION().PUBLIC().SIGNATURE(void, Execute, RenderPassContext&);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(int, PickFrame, int, float, bool, float, float, float);
    FUNCTION().PROTECTED().SIGNATURE(bool, EnsureSoft);
    FUNCTION().PROTECTED().SIGNATURE(bool, EnsurePlain);
    FUNCTION().PROTECTED().SIGNATURE(void, CollectItems, const RenderPassContext&, const Vec3F&);
    FUNCTION().PROTECTED().SIGNATURE(void, DrawEmitter, const Item&, const Ref<Material>&, const Vec3F&, const Vec3F&, const Vec3F&, const Vec3F&);
}
END_META;
// --- END META ---
