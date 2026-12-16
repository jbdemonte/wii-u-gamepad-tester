#pragma once
namespace testpad {
constexpr int tabStart=24,tabStep=135,tabWidth=131,tabTop=16,tabHeight=48;
namespace diag {
constexpr int menuX=262,menuY=72,menuW=278,menuH=60,menuStepX=290,menuStepY=68;
constexpr int portX=24,portY=72,portW=397,portH=98,portStepX=409,portStepY=110;
constexpr int backX1=203,backY0=410,actionX0=610,actionY0=410;
constexpr int resumeX0=216,resumeX1=401;
constexpr int testsX0=610,testsX1=853,testsY0=410,testsY1=479;
constexpr int motionX0=0,motionX1=203,motionY0=410,motionY1=479;
constexpr int tabY0=72,tabY1=111;
constexpr int tabX0[]={28,294,560},tabX1[]={293,559,825};
constexpr int detailsX0=216,detailsX1=401,detailsY0=410,detailsY1=479;
constexpr int pointerX0=44,pointerX1=810,pointerY0=128,pointerY1=352;
constexpr int connModeY0=tabY0,connModeY1=tabY1;
static constexpr auto& connModeX0=tabX0;
static constexpr auto& connModeX1=tabX1;
constexpr int connBackX0=0,connBackX1=backX1;
constexpr int connPrimaryX0=actionX0,connPrimaryX1=853;
constexpr int connSecondaryX0=resumeX0,connSecondaryX1=resumeX1;
constexpr int connButtonY0=410,connButtonY1=479;
}
}
