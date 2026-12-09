// 战场表现：搭场景、同步单位、处理点选。只读规则层的状态和事件，所有改动都走 Apply。

#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"
#include "GameFramework/Actor.h"
#include "View/BattleArt.h"
#include "BattleView.generated.h"

class APaperUnitActor;
class FBattle;
class UBattleSubsystem;
class UCameraComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class UTexture2D;
struct FUnitArtSet;

enum class EBattleSelect : uint8 { None, Unit, Belt, Card };

// 飘字和头顶血条由 HUD 画，这里只存数据。
struct FBattleFloater
{
	FVector World = FVector::ZeroVector;
	FString Text;
	FLinearColor Color = FLinearColor::White;
	float Age = 0.f;
};

UCLASS()
class XUEYUANLU_API ABattleView : public AActor
{
	GENERATED_BODY()

public:
	ABattleView();

	virtual void Tick(float DeltaSeconds) override;

	// 由 PlayerController 转来的点击：屏幕上的鼠标射线已经换算成地面坐标。
	void ClickGround(const FVector& World);
	// 鼠标点击：Mouse 是视口像素，Ground 是鼠标射线落在地面的点。
	// 先按单位的图找（猫站着，图会盖住后一格），再按放大一圈的范围找；点到敌方城堡的图也算点大本营。
	void ClickScreen(const FVector2D& Mouse, const FVector& Ground, const APlayerController* Controller);
	// 第 2 关走完第一步后，引导去打敌方大本营（打中一下前都开着）
	bool IsBaseGuideOn() const;
	void SelectBelt(int32 Slot);
	void BeginCard(ECard Card);
	void ClearSelection();
	void ClickCell(FCell Cell); // 控制台 Cat.Click 也走这里，方便不开窗口核对

	FBattle* GetBattle() const;
	UBattleSubsystem* GetSubsystem() const;
	const FBattleArt& GetArt() const { return Art; }
	const TArray<FBattleFloater>& GetFloaters() const { return Floaters; }

	FVector CellToWorld(FCell Cell) const;
	FCell WorldToCell(const FVector& World) const;
	FVector BaseWorld(ESide Side) const;
	APaperUnitActor* FindUnitActor(int32 UnitId) const;
	EBattleSelect GetSelect() const { return Select; }
	int32 GetSelectedUnit() const { return SelectedUnit; }
	int32 GetSelectedSlot() const { return SelectedSlot; }
	ECard GetSelectedCard() const { return SelectedCard; }
	const FString& GetHint() const { return Hint; }
	// 引导手指要指的地方，画布坐标。这一关没有引导或已完成时返回假。
	// bOutUi 为真时指的是界面按钮，不随相机移动。
	bool GetGuidePoint(FVector2D& OutCanvas, bool& bOutUi) const;
	// 调试用：不跟鼠标，把相机固定在某个偏移上（-1~1）。
	TOptional<FVector2D> CameraOverride;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

private:
	void OnBattleStarted();
	void RebuildScene();
	void ClearQuads(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads);
	UProceduralMeshComponent* AddMesh(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector2D>& UVs, UTexture* Texture, const FLinearColor& Tint, int32 Priority, bool bAttached);
	UProceduralMeshComponent* AddQuad(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads, const FVector Corners[4], UTexture* Texture, const FLinearColor& Tint, int32 Priority, bool bAttached = false);
	UProceduralMeshComponent* AddFlatQuad(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads, const FVector2D& Pos, const FVector2D& Size, UTexture* Texture, const FLinearColor& Tint, int32 Priority);
	void AddFloorLayer(const FArtLayer& Layer, const FVector2D& Offset);
	void AddStandLayer(const FArtLayer& Layer, const FVector2D& Offset, TArray<FVector>* OutCorners = nullptr);
	FCell PickCell(const FVector2D& Mouse, const FVector& Ground, const APlayerController* Controller) const;
	void AddHudLayer(const FArtLayer& Layer);
	void AddCastle(FName Side, int32 Tier, const FVector2D& Corner);
	void AddStandingTile(const FArtLayer& Layer, const FVector2D& RectPos, const FVector2D& RectSize, double CellBottom);
	void SyncCamera(float DeltaSeconds);

	void SyncUnits(float DeltaSeconds);
	void SyncTerrain();
	void SyncHighlights();
	void ProcessEvents();
	void ProcessEvent(const FBattleEvent& Event);
	void AddFloater(const FVector& World, const FString& Text, const FLinearColor& Color);
	void ApplyCommand(const FBattleCommand& Command);

	APaperUnitActor* SpawnUnit(const FUnit& Unit);
	FUnitArtSet UnitArt(const FUnit& Unit);
	UTexture2D* LoadUnitTexture(const FString& Name);
	FVector2D CellCenterFlat(FCell Cell) const;
	int32 UnitPriority(const FVector& World) const;

	FBattleArt Art;
	bool bArtLoaded = false;
	FArtBoard Board;
	FDelegateHandle StartedHandle;
	FVector CameraSway = FVector::ZeroVector;
	float IntroAge = 0.f;
	int32 ShownPlayerTier = 0;

	UPROPERTY() TObjectPtr<UMaterialInterface> LayerMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> UnitMaterial;
	UPROPERTY() TObjectPtr<UTexture2D> ShadowTexture;
	// 读过的单位贴图（含受击、闭眼），名字找不到时存空
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> UnitTextures;

	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> SceneQuads;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> TerrainQuads;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> HighlightQuads;
	UPROPERTY() TMap<int32, TObjectPtr<APaperUnitActor>> UnitActors;
	// 正在播死亡或合成动画的单位，到时间销毁
	UPROPERTY() TMap<TObjectPtr<APaperUnitActor>, float> DyingActors;

	TArray<ETerrain> ShownTerrain;
	TArray<FVector> EnemyCastleCorners; // 敌方城堡各张图的四角（世界坐标），点选大本营用
	bool bShownTide = false;
	int32 NextEvent = 0;
	TArray<FBattleFloater> Floaters;
	FString Hint;

	EBattleSelect Select = EBattleSelect::None;
	int32 SelectedUnit = INDEX_NONE;
	int32 SelectedSlot = INDEX_NONE;
	ECard SelectedCard = ECard::Water;
	TOptional<FCell> SwapFirst;
};
