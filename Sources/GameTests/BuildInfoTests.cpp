#include "o2/stdafx.h"
#include "o2/Utils/FileSystem/FileSystem.h"
#include "o2/Utils/Serialization/DataValue.h"
#include "o2libs/o2libs.h"
#include <gtest/gtest.h>

using namespace o2;

// The game's build macros reach o2Build through O2LIBS_START
TEST(GameBuildInfo, VersionComesFromGameInfo)
{
	DataDocument info;
	ASSERT_TRUE(info.LoadFromFile(String(GAME_SOURCE_DIR) + "/GameInfo.json"));

	EXPECT_EQ(String(GAME_VERSION), String(info["version"].GetString()));
	EXPECT_EQ(GAME_BUILD_NUMBER, (int)info["build"]);
	EXPECT_EQ(o2Build.GetVersion(), String(GAME_VERSION));
	EXPECT_EQ(o2Build.GetNumber(), GAME_BUILD_NUMBER);
}

TEST(GameBuildInfo, ConfigurationAndStoreMatchTheMacros)
{
	EXPECT_EQ(o2Build.IsDebug(), (bool)GAME_CONFIG_DEBUG);
	EXPECT_EQ(o2Build.IsProduction(), (bool)GAME_CONFIG_PRODUCTION);
	EXPECT_NE(GAME_CONFIG_DEBUG, GAME_CONFIG_PRODUCTION);
	EXPECT_EQ(o2Build.GetStoreName(), String(O2LIBS_BUILD_STORE_NAME));
	EXPECT_EQ(GAME_STORE_NONE + GAME_STORE_APPSTORE + GAME_STORE_GOOGLEPLAY + GAME_STORE_YANDEX + GAME_STORE_POKI, 1);
	EXPECT_EQ(o2Build.IsStage(), o2Build.GetEnvironment() == "stage");
}
