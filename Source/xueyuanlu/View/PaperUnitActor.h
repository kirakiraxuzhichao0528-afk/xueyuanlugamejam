// 单位：一张站着的贴图片加脚下的影子。猫、主角、元素怪、Boss 共用。
// 不用骨骼动画（2026-11-08 定）：动作全靠整张图位移、缩放、闪白、换表情图，
// 摆动在材质 M_Unit 里做（图的上半部随时间左右晃，脚不动）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "PaperUnitActor.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UTexture2D;

// 一个单位的三张表情图。受击、闭眼没有时用平常那张。
struct FUnitArtSet
{
	UTexture2D* Normal = nullptr;
	UTexture2D* Hit = nullptr;
	UTexture2D* Blink = nullptr;
};

UCLASS()
class XUEYUANLU_API APaperUnitActor : public AActor
{
	GENERATED_BODY()

public:
	APaperUnitActor();

	virtual void Tick(float DeltaSeconds) override;

	// 生成后调一次。Seed 决定眨眼和摆动的节奏，各单位错开；影子的排序固定在所有站着的东西之下。
	void Setup(const FUnitArtSet& InArt, UMaterialInterface* UnitMaterial, UMaterialInterface* ShadowMaterial, UTexture2D* ShadowTexture, int32 Seed, int32 ShadowPriority);
	// 图片高度（世界单位，不含留边）和脚下影子的宽度
	void SetSize(double Height, double ShadowWidth, double ShadowDepthScale);
	void SetArt(const FUnitArtSet& InArt);
	void SetElite(bool bElite);
	void SetSortPriority(int32 Priority);

	void PlayAttack(const FVector& TowardWorld);
	void PlayHit();
	void PlayMerge();
	void PlayDie(float Seconds);

	// 头顶的世界坐标，血条画在这里
	FVector GetHeadWorld() const;
	// 点选用：图在屏幕上占的框（视口像素）。bExpanded 时四周再放大一圈（放大多少在 cpp 开头）
	FBox2D GetPickRect(const APlayerController* Controller, bool bExpanded) const;
	// 点选用：脚下格子四边各放大几成格宽
	static double GetPickCellExpand();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Paper")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Paper")
	TObjectPtr<UProceduralMeshComponent> Sprite;

	UPROPERTY(VisibleAnywhere, Category = "Paper")
	TObjectPtr<UProceduralMeshComponent> Shadow;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SpriteMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ShadowMaterialInstance;

private:
	void RebuildSprite();
	void RebuildShadow();
	UTexture2D* CurrentTexture() const;

	FUnitArtSet Art;
	double Height = 100.0;
	double SpriteHalfW = 0.0; // 图片四角（本地坐标），点选时投到屏幕上
	double SpriteTop = 0.0;
	double SpriteBottom = 0.0;
	double ShadowWidth = 60.0;
	double ShadowDepth = 30.0;
	bool bElite = false;
	FRandomStream Random;

	float Age = 0.f;
	float Phase = 0.f;
	FVector LastLocation = FVector::ZeroVector;
	float HopPhase = 0.f;
	float HopAmount = 0.f;
	FVector AttackDir = FVector::ZeroVector;
	float AttackAge = -1.f;
	float HitAge = -1.f;
	float MergeAge = -1.f;
	float DieAge = -1.f;
	float DieSeconds = 0.7f;
	float NextBlink = 3.f;
	float BlinkLeft = 0.f;
	UTexture2D* ShownTexture = nullptr;
};
