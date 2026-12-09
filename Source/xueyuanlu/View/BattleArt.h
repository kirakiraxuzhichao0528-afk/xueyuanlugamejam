// 场景分层、棋盘和相机的数据，以及「画布坐标 ↔ 世界坐标」的换算。
// 美术的 PSD 是一张 3840×2160 的画布，效果图就是从默认相机看到的样子。摆进 3D 时保证默认相机看和效果图一致：
// 格子和地形块在画布上是平视的，平铺在地面；投影和花草已经带透视，反投影到地面；
// 城堡、树这些站在地上，按脚的位置算离相机多远；书和信息页贴在相机上。

#pragma once

#include "CoreMinimal.h"

// 传送带槽位的位置，画布坐标。没有美术图，是占位布局。
namespace CatLayout
{
	const double BeltX = 500.0;
	const double BeltY = 1360.0;
	const double BeltW = 190.0;
	const double BeltH = 110.0;
	const double BeltGap = 12.0;
}

struct FArtLayer
{
	FName Id;
	FName Kind;  // screen 背后，front 单位前面，grid 地面，tile 地形块，ui 界面
	FName Group;
	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D Size = FVector2D::ZeroVector;
	int32 Order = 0;
	double CellX = 0.0;
	double FootY = 0.0;
};

struct FArtBoard
{
	FName Texture;
	FVector2D Origin = FVector2D::ZeroVector;
	FVector2D Cell = FVector2D::ZeroVector;
	// 城堡和炮台的手动微调，画布像素
	FVector2D PlayerNudge = FVector2D::ZeroVector;
	FVector2D EnemyNudge = FVector2D::ZeroVector;
};

struct FUiRect
{
	FName Space;
	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D Size = FVector2D::ZeroVector;
};

struct FCastleArt
{
	FName Id;
	FName Side;
	int32 Tier = 1;
	bool bShadow = false;
	FVector2D Offset = FVector2D::ZeroVector; // 相对主体左上角
	FVector2D Size = FVector2D::ZeroVector;
	FVector2D Corner = FVector2D::ZeroVector; // 主体上卡凸出格的角
};

// 读 DT_UiLayout，界面摆放共用
bool LoadUiLayout(TMap<FName, FUiRect>& Out);

struct FBattleArt
{
	TArray<FArtLayer> Layers;
	TMap<FName, FArtBoard> Boards;
	TArray<FCastleArt> Castles;
	TMap<FName, FUiRect> Ui;

	double YScale = 1.0;
	double Focal = 1.0;
	FVector2D Center = FVector2D::ZeroVector;
	FVector2D ViewSize = FVector2D::ZeroVector;
	FVector CameraPos = FVector::ZeroVector;
	double PitchDegrees = 0.0;
	double FovDegrees = 0.0;
	double TileCellY = 0.0;
	FVector2D TileCell = FVector2D::ZeroVector;
	// 城堡主体画出来的那个角（图层的外框比它大），画布坐标
	FVector2D CatCastleCorner = FVector2D::ZeroVector;
	FVector2D EnemyCastleCorner = FVector2D::ZeroVector;
	double SwayX = 0.0;
	double SwayY = 0.0;
	double IntroPush = 0.0;
	double IntroSeconds = 0.0;

	bool Load(FString& OutError);

	const FArtLayer* FindLayer(FName Id) const;

	FVector CameraForward() const;
	FVector CameraUp() const;
	FVector CameraRight() const { return FVector(0, 1, 0); }

	// 画布上的平视坐标 → 地面上的世界坐标
	FVector FlatToWorld(const FVector2D& Flat) const;
	FVector2D WorldToFlat(const FVector& World) const;
	// 画布坐标当屏幕坐标用 → 相机前方 Depth 处的世界坐标（贴屏幕的层用）
	FVector ScreenToWorld(const FVector2D& Canvas, double Depth) const;
	// 默认相机下，穿过画布这一点的视线落在地面的位置
	FVector GroundFromCanvas(const FVector2D& Canvas) const;
	// 离默认相机的深度（沿视线方向）
	double DepthOf(const FVector& World) const;
	// 地面上的平视坐标投到屏幕后的画布坐标
	FVector2D FlatToScreen(const FVector2D& Flat) const;
};
