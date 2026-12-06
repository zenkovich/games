extern void __RegisterEnum__CastleDecor__Place();
extern void __RegisterEnum__CastleMaterialInfo__Fracture();
extern void __RegisterEnum__CastleArchitect__Layout();
extern void __RegisterEnum__CastleArchitect__Top();
extern void __RegisterEnum__CastlePieceDef__Kind();
extern void __RegisterEnum__CastlePieceDef__Shape();
extern void __RegisterEnum__CastleJointDef__Kind();
extern void __RegisterClass__CastleTheme();
extern void __RegisterClass__CastleDecor();
extern void __RegisterClass__CastleMaterialInfo();
extern void __RegisterClass__Castle();
extern void __RegisterClass__EffectPool();
extern void __RegisterClass__PyramidSpawner();
extern void __RegisterClass__PostProcessBeginPass();
extern void __RegisterClass__PostProcessPass();
extern void __RegisterClass__SoftLightingPass();
extern void __RegisterClass__StableShadowPass();
extern void __RegisterClass__RotatorBalance();
extern void __RegisterClass__RotatorComponent();
extern void __RegisterClass__AimArea();
extern void __RegisterClass__Projectile();
extern void __RegisterClass__TrajectoryLine();
extern void __RegisterClass__Weapon();
extern void __RegisterClass__WeaponController();


extern void InitializeTypesGameLib()
{
    __RegisterEnum__CastleDecor__Place();
    __RegisterEnum__CastleMaterialInfo__Fracture();
    __RegisterEnum__CastleArchitect__Layout();
    __RegisterEnum__CastleArchitect__Top();
    __RegisterEnum__CastlePieceDef__Kind();
    __RegisterEnum__CastlePieceDef__Shape();
    __RegisterEnum__CastleJointDef__Kind();
    __RegisterClass__CastleTheme();
    __RegisterClass__CastleDecor();
    __RegisterClass__CastleMaterialInfo();
    __RegisterClass__Castle();
    __RegisterClass__EffectPool();
    __RegisterClass__PyramidSpawner();
    __RegisterClass__PostProcessBeginPass();
    __RegisterClass__PostProcessPass();
    __RegisterClass__SoftLightingPass();
    __RegisterClass__StableShadowPass();
    __RegisterClass__RotatorBalance();
    __RegisterClass__RotatorComponent();
    __RegisterClass__AimArea();
    __RegisterClass__Projectile();
    __RegisterClass__TrajectoryLine();
    __RegisterClass__Weapon();
    __RegisterClass__WeaponController();
}