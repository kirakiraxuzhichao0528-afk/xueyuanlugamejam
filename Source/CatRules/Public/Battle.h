// 一局战斗。固定步长推进，所有改状态的操作走 Apply，同种子同指令得到同一局。

#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

class CATRULES_API FBattle
{
public:
	FBattle(const FRulesConfig& InRules, const FLevelConfig& InLevel, const FBattleSetup& InSetup);

	// 推进一步。CanAdvance 为假或已分胜负时什么也不做。
	void Step();
	bool CanAdvance() const;

	// 验证用：让机器人操作我方，走和玩家一样的 Apply。
	void RunBot();

	bool Apply(const FBattleCommand& Command, FString* OutError = nullptr);

	const FBattleState& GetState() const { return State; }
	const FLevelConfig& GetLevel() const { return Level; }
	const FRulesConfig& GetRules() const { return Rules; }
	const FBattleSetup& GetSetup() const { return Setup; }
	const TArray<FBattleEvent>& GetEvents() const { return Events; }
	const TArray<FBattleCommand>& GetCommands() const { return Commands; }

	// 给表现层高亮与控制台校验用的查询。
	const FUnit* FindUnit(int32 UnitId) const;
	const FUnit* UnitAt(FCell Cell) const;
	TArray<FMoveOption> GetMovable(const FUnit& Unit) const;
	TArray<FAttackTarget> GetAttackTargets(const FUnit& Unit) const;
	TArray<FCell> GetDeploySpots(ESide Side) const;
	TArray<FCell> GetCardTargets(ECard Card) const;
	ETerrain TerrainAt(FCell Cell) const;
	bool InTide(FCell Cell) const;
	FBattleReward ComputeReward(bool bFirstClear) const;
	// 输了按本局杀敌数给的碎片
	int32 ComputeLoseShards() const;
	// 能打到某方大本营的格子（紧贴凸出格的那几格），引导高亮用
	TArray<FCell> GetBaseAttackCells(ESide BaseSide) const;

	// 伤害公式：克制 × 攻方地形 × 守方地形，四舍五入，最低 1。
	// bExpectDodge 为真时再乘（1 - 闪避率），给 AI 估分用；闪避本身由攻击流程另外掷骰。
	static int32 CalcDamage(const FRulesConfig& Rules, int32 Atk, EElement AttElement, ETerrain AttTerrain, EElement DefElement, ETerrain DefTerrain, bool bExpectDodge);

	FString Dump() const;
	FString DescribeEvent(const FBattleEvent& Event) const;

private:
	FRandomStream& Stream(ERandomStream Which) { return State.Streams[(int32)Which]; }
	bool InBounds(FCell Cell) const;
	int32 CellIndex(FCell Cell) const;
	bool IsBlocked(FCell Cell) const;
	bool IsBaseCell(FCell Cell, ESide Side) const;
	bool IsAnyBaseCell(FCell Cell) const;
	bool CanHitBase(FCell From, ESide BaseSide) const;
	bool CanMerge(const FUnit& A, const FUnit& B) const;
	FUnit* FindUnitMutable(int32 UnitId);
	void Emit(const FBattleEvent& Event);

	FUnit MakeUnit(ESide Side, EElement Element, int32 UnitLevel, bool bElite, FCell Cell);
	void ApplyLevelStats(FUnit& Unit) const;
	EElement RandomElement(ERandomStream Which);
	EElement RandomEnemyElement();
	void PlaceInitialUnits();
	void AddToBelt(ESide Side);
	void TryRefillBelt(ESide Side);

	void TickMechanics();
	void ActEnemies();
	void AutoAttackPlayers();
	void TickBases();
	bool BaseFire(ESide Side);

	void DoAttack(int32 AttackerId, const FAttackTarget& Target);
	void OnUnitDeath(int32 UnitId);
	void DoMerge(int32 MoverId, int32 TargetId);
	void CheckEnd();
	void Finish(EBattleResult Result);
	void ReleaseGuideIf(EGuideAction Done);
	void PushHistory();

	// 敌人 AI（BattleAI.cpp）。
	void EnemyAct(int32 UnitId);
	void EnemyDeploy();
	void EnemyUseCard();
	FAttackTarget ChooseTarget(const FUnit& Attacker, const TArray<FAttackTarget>& Targets) const;
	TOptional<FCell> ChooseEnemyGoal(const FUnit& Unit);
	TOptional<FCell> DefenseGoal(const FUnit& Unit) const;
	bool IsRaider(const FUnit& Unit) const;
	bool UnitFrozen(const FUnit& Unit) const;
	void LockIntents();
	bool IntentStillValid(const FUnit& Unit) const;
	FUnitIntent DecideIntent(const FUnit& Unit);
	bool WillTideSoon(FCell Cell) const;
	bool CanCrossBoard() const;
	bool TryEnemyRift();
	TOptional<FCell> BestEnemyMove(const FUnit& Unit, FCell Goal);
	int32 BfsDistance(FCell From, FCell To) const; // 走不到返回 INDEX_NONE
	int32 GoalDistance(FCell From, FCell Goal) const; // 目标是大本营时，算到相连三格里最近的一格

	bool ApplyMove(const FBattleCommand& Command, FString& Error);
	bool ApplyAttack(const FBattleCommand& Command, FString& Error);
	bool ApplyDeploy(const FBattleCommand& Command, FString& Error);
	bool ApplyCard(const FBattleCommand& Command, FString& Error);
	bool ApplyRedeem(const FBattleCommand& Command, FString& Error);
	bool ApplyUpgrade(FString& Error);
	bool ApplyUndo(FString& Error);

	FRulesConfig Rules;
	FLevelConfig Level;
	FBattleSetup Setup;
	FBattleState State;
	TArray<FBattleState> History;
	TArray<FBattleEvent> Events;
	TArray<FBattleCommand> Commands;
};
