extern void __RegisterClass__OrchardView();
extern void __RegisterClass__PyramidSpawner();
extern void __RegisterClass__RotatorBalance();
extern void __RegisterClass__RotatorComponent();


extern void InitializeTypesGameLib()
{
    __RegisterClass__OrchardView();
    __RegisterClass__PyramidSpawner();
    __RegisterClass__RotatorBalance();
    __RegisterClass__RotatorComponent();
}