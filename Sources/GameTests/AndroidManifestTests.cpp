#include "o2/stdafx.h"
#include "gtest/gtest.h"

#include <fstream>
#include <sstream>

#include "CastleTestHelpers.h"

// Live-ops configs and the player saves go over HTTP: without INTERNET every request fails to connect
TEST(AndroidManifest, ReleaseRequestsInternet)
{
    std::ifstream file(CastleTestHelpers::RepoPath("Platforms/Android/app/src/main/AndroidManifest.xml").Data());
    ASSERT_TRUE(file.good());

    std::stringstream text;
    text << file.rdbuf();
    EXPECT_NE(text.str().find("<uses-permission android:name=\"android.permission.INTERNET\" />"), std::string::npos);
}
