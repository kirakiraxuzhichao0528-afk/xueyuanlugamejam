// 局外流程：标题页 → 序章 → 前三关 → 主页 / 地图 → 选卡 → 战斗 → 结算，以及存档。

#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"
#include "GameFramework/SaveGame.h"
#include "Math/RandomStream.h"
#include "MetaGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MetaSubsystem.generated.h"

class UAudioComponent;
class UFileMediaSource;
class UMediaPlayer;
class UMediaSoundComponent;
class UMediaTexture;
class UBattleSubsystem;

UENUM()
enum class ECatScreen : uint8 { None, Story, Home, Map, Tree, Codex, Deck, Battle, Gm, Title, Movie, Book };

UCLASS()
class UCatSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Coins = 0;
	UPROPERTY() bool bIntroDone = false;
	UPROPERTY() bool bTreeUnlocked = false;
	UPROPERTY() bool bTreeUnlockShown = false;
	UPROPERTY() TArray<FName> Done;
	UPROPERTY() TArray<FName> TreeOwned;
	UPROPERTY() TArray<FName> Codex;
	UPROPERTY() TArray<FName> SeenStories;
	UPROPERTY() int32 RandomSeed = 1;
	UPROPERTY() float Volume = 1.f;
};

UCLASS()
class XUEYUANLU_API UMetaSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// 进游戏时调一次，先停在标题页。ForceLevel 不为空时直接进那一关（调试用）。
	void Begin(FName ForceLevel, int32 ForceSeed);
	// 标题页点开始：先全屏播开局动画（可跳过），播完直接进教学关（没打完的前三关），否则回主页。
	void StartFromTitle();
	// 剧情书里重看开局动画，看完回剧情书
	void ReplayOpening();
	// 开局动画播完或被点掉
	UFUNCTION() void FinishMovie();
	UMediaTexture* GetMovieTexture() const { return MovieTexture; }

	ECatScreen GetScreen() const { return Screen; }
	FMetaGame& GetGame() { return Game; }
	const FStoryEntry& GetStory() const { return Story; }
	// 有多张图的剧情当前翻到第几张（从 0 起）
	int32 GetStoryPage() const { return StoryPage; }
	const TArray<ECard>& GetDeck() const { return Deck; }
	const FBattleReward& GetLastReward() const { return LastReward; }
	// 上一局输了按杀敌数给的碎片（赢了是 0）
	int32 GetLastLoseShards() const { return LastLoseShards; }
	bool HasSeenStory(FName StoryId) const { return Game.Save.SeenStories.Contains(StoryId); }
	bool WasFirstClear() const { return bLastFirstClear; }

	void ShowScreen(ECatScreen NewScreen);
	void ShowStory(FName StoryId, TFunction<void()> OnDone);
	void ShowMessage(const FString& Title, const FString& Text, TFunction<void()> OnDone);
	void StoryContinue();

	void ClickNode(FName NodeId);
	void BuyTree(FName Id);
	void ChooseCard(ECard Card);
	void StartLevel(FName Level, TOptional<ECard> Chosen, int32 ForceSeed = 0);

	// 战斗界面发现分出胜负时调，只生效一次。
	void SettleBattle();
	void AfterResult();
	void RetryBattle();
	void LeaveBattle();

	void AddCoins(int32 Amount);
	void ResetSave();

	// 设置页叠在当前画面上。战斗中打开会暂停，关上恢复。
	void OpenSettings(bool bInBattle);
	void CloseSettings();
	bool IsSettingsOpen() const { return bSettingsOpen; }
	bool IsSettingsInBattle() const { return bSettingsInBattle; }
	void SetVolume(float Value);

	// 屏幕变了，界面要重建。
	FSimpleMulticastDelegate OnScreenChanged;

private:
	void ShowEntry(const FStoryEntry& Entry, TFunction<void()> OnDone);
	void PlayOpening(TFunction<void()> OnDone);
	TFunction<void()> MovieDone;
	int32 LastLoseShards = 0;
	// 背景音乐：战斗放 BgmBattle，其他所有界面（含剧情）放 BgmMeta；开局动画时停
	void PlayMusic(const TCHAR* Track);
	UPROPERTY() TObjectPtr<UAudioComponent> Music;
	UPROPERTY() TObjectPtr<UMediaPlayer> MoviePlayer;
	UPROPERTY() TObjectPtr<UMediaTexture> MovieTexture;
	UPROPERTY() TObjectPtr<UFileMediaSource> MovieSource;
	UPROPERTY() TObjectPtr<UMediaSoundComponent> MovieSound;
	FString MusicTrack;
	void LoadSave();
	void WriteSave();
	bool LoadConfig(FString& OutError);
	void StartNode(const FMapNode& Node);
	void GoToNextAfterProgress();
	UBattleSubsystem* GetBattles() const;

	FMetaGame Game;
	bool bConfigLoaded = false;
	ECatScreen Screen = ECatScreen::None;
	FStoryEntry Story;
	int32 StoryPage = 0;
	TFunction<void()> StoryDone;
	TArray<ECard> Deck;
	FName DeckLevel;
	FName CurrentLevel;
	TOptional<ECard> CurrentCard;
	bool bSettled = false;
	FBattleReward LastReward;
	bool bLastFirstClear = false;
	FRandomStream Random;
	bool bSettingsOpen = false;
	bool bSettingsInBattle = false;
	bool bPausedBeforeSettings = false;
};
