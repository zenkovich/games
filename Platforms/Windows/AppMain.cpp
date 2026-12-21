#include "GameApplication.h"
#include "o2/O2.h"
#include "o2libs/o2libs.h"

#include <cstdlib>

extern void InitializeTypesGameLib();

int main()
{
	INITIALIZE_O2;
	InitializeTypesGameLib();
	O2LIBS_INITIALIZE_TYPES;

	// Checks run the game with no window to see: out of the Dock, never taking the focus, fully transparent
	if (getenv("O2_INVISIBLE_WINDOW"))
		o2::Integration::SetBackgroundWindow(true);

	auto app = mmake<GameApplication>();
	app->Initialize();
	O2LIBS_START;
	app->Launch();

	return 0;
}
