// 持有当前这一局：读数据、按固定步长推进、把事件打进日志。S3 的表现层也从这里取状态和事件。

#pragma once

#include "CoreMinimal.h"
#include "Battle.h"
#include "Battle/BattleData.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BattleSubsystem.generated.h"

UCLASS()
class XUEYUANLU_API UBattleSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	bool StartBattle(FName LevelId, int32 Seed);
	bool StartBattle(FName LevelId, const FBattleSetup& Setup);
	const FLevelConfig* FindLevel(FName LevelId);
	void SetPaused(bool bInPaused) { bPaused = bInPaused; }
	bool IsPaused() const { return bPaused; }
	void StepBattle(int32 Count);
	bool ApplyCommand(const FBattleCommand& Command);
	// 最近一次被规则拒绝的原因（给界面弹提示用），取走后清空
	FString TakeRejection() { FString Out = MoveTemp(LastRejection); LastRejection.Reset(); return Out; }
	void GiveAllCards(int32 Uses);
	void LogDump();

	// 不开画面直接跑完：解除引导、自动攻击，我方不走位。用来核对规则和确定性。
	void Simulate(FName LevelId, int32 Seed, int32 MaxSteps, bool bQuiet, bool bBot = false);

	FBattle* GetBattle() const { return Battle.Get(); }
	bool EnsureData();
	const TArray<FName>& GetLevelOrder() const { return Data.LevelOrder; }

	// 开了新的一局，表现层要重搭场景。
	FSimpleMulticastDelegate OnBattleStarted;

private:
	bool Tick(float DeltaTime);
	void FlushEvents();
	FBattleSetup MakeSetup(const FLevelConfig& Level, int32 Seed) const;

	FBattleData Data;
	bool bDataLoaded = false;
	TUniquePtr<FBattle> Battle;
	int32 NextEvent = 0;
	bool bPaused = false;
	FString LastRejection;
	float Accumulator = 0.f;
	FTSTicker::FDelegateHandle TickHandle;
};
