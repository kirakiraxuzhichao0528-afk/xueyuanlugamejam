// 局外规则：地图解锁、成长树、碎片、图鉴。和战斗规则一样只依赖 Core，存档和界面在游戏模块。

#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

struct FTreeItem
{
	FName Id;
	FName Kind; // buff / carduse / card / elite
	FName Buff; // atk / hp / speed
	int32 Value = 0;
	FString Label;
	int32 Price = 0;
	TArray<FName> Parents;
	TOptional<ECard> Card;
	TOptional<EElement> Elite;
	FVector2D Pos = FVector2D::ZeroVector; // 百分比
};

struct FMapNode
{
	FName Id;
	FName Type; // start / battle / chest / event / elite / boss / end
	int32 Col = 0;
	int32 Row = 0;
	int32 Num = 0;
	FName Level;
	TArray<FName> Pre;
	int32 Branch = 0; // 同一个非 0 编号的节点互斥
};

struct FMapCell
{
	int32 Col = 0;
	int32 Row = 0;
	FName Terrain;
};

struct FMapEdge
{
	FCell From;
	FCell To;
};

struct FStoryEntry
{
	FString Title;
	FString Text;
	TArray<FString> Images; // 没有图时只显示文字
};

struct FMetaConfig
{
	TArray<FTreeItem> Tree;
	TArray<FMapNode> Nodes;
	TArray<FMapCell> Cells;
	TArray<FMapEdge> Edges;
	TMap<FName, FStoryEntry> Stories;
	TArray<FName> StoryOrder; // 剧情表的行序，剧情书照这个排
	int32 BaseCardUses = 0;
	double ChestMean = 0;
	double ChestDev = 0;
	int32 ChestMin = 0;
	int32 ChestMax = 0;
	double EventMean = 0;
	double EventDev = 0;
	int32 EventMin = 0;
	int32 EventMax = 0;
	int32 DeckChoices = 0;
	TArray<FName> LinearLevels; // 前几关不走地图，连着打
	FName MapUnlockNode;
	TArray<FName> TreeUnlockNodes;
};

struct FMetaSave
{
	int32 Coins = 0;
	bool bIntroDone = false;
	bool bTreeUnlocked = false;
	bool bTreeUnlockShown = false;
	TArray<FName> Done;
	TArray<FName> TreeOwned;
	TArray<FName> Codex;
	TArray<FName> SeenStories; // 看过的剧情，剧情书里只有这些能点开
	int32 RandomSeed = 1;
	float Volume = 1.f;
};

class CATRULES_API FMetaGame
{
public:
	FMetaConfig Config;
	FMetaSave Save;

	const FMapNode* FindNode(FName Id) const;
	const FMapNode* FindNodeForLevel(FName Level) const;
	const FTreeItem* FindTreeItem(FName Id) const;

	bool IsDone(FName NodeId) const { return Save.Done.Contains(NodeId); }
	bool IsSkipped(FName NodeId) const;
	bool IsUnlocked(FName NodeId) const;
	bool IsPlayable(FName NodeId) const;
	bool IsMapUnlocked() const { return IsDone(Config.MapUnlockNode); }
	FName NextLinearLevel() const; // NAME_None 表示前几关打完了

	bool IsTreeOwned(const FTreeItem& Item) const { return Save.TreeOwned.Contains(Item.Id); }
	bool CanBuyTree(const FTreeItem& Item) const;
	bool BuyTree(FName Id);

	TArray<ECard> UnlockedCards() const;
	// 从已解锁的卡里随机抽几张给玩家选
	TArray<ECard> DrawDeck(FRandomStream& Random) const;
	void FillSetup(FBattleSetup& Setup, const FLevelConfig& Level, TOptional<ECard> Chosen) const;

	// 打完一关：加碎片、记通关。返回奖励，输了返回空奖励。
	void AddCoins(int32 Amount) { Save.Coins += Amount; }
	void MarkDone(FName NodeId);
	// 从这一局的事件里记图鉴
	void RecordCodex(const TArray<FBattleEvent>& Events, const FBattleState& State, const FLevelConfig& Level);
	bool HasCodex(FName Id) const { return Save.Codex.Contains(Id); }
	static FName CodexId(ESide Side, EElement Element, int32 UnitLevel);
	static FName BossCodexId(EElement Element);

	int32 RollSpecial(FName Type, FRandomStream& Random) const;
};
