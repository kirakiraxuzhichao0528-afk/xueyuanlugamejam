// 战斗界面：书签卡牌、暂停撤回、魔法石和卡次数、选中单位的信息、传送带、换猫升级、提示、胜负，GM 只在开发版。
// 文字一律霞鹜文楷，底板用撕边纸条（View/CatUiStyle）。
// 全部用代码搭，位置按画布坐标换算成取景框里的比例，所以窗口大小变了也对得上美术。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleTypes.h"
#include "BattleWidget.generated.h"

class ABattleView;
class UBattleSubsystem;
class UButton;
class UCanvasPanel;
class UCanvasPanelSlot;
class UImage;
class UTexture2D;
class UTextBlock;

// UButton 的点击是动态多播，只能绑 UFUNCTION，所以每个按钮配一个转发对象。
UCLASS()
class UBattleClickHandler : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> Handler;

	UFUNCTION() void Run() { if (Handler) { Handler(); } }
};

UCLASS()
class XUEYUANLU_API UBattleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UCanvasPanelSlot* Place(UWidget* Widget, double X, double Y, double W, double H);
	// 已经放好的控件换位置
	void MoveTo(UWidget* Widget, double X, double Y, double W, double H);
	UButton* MakeArtButton(FName Layer, TFunction<void()> OnClick);
	UButton* MakeTextButton(double X, double Y, double W, double H, const FString& Label, const FLinearColor& Color, TFunction<void()> OnClick, UTextBlock** OutText = nullptr);
	UTextBlock* MakeText(double X, double Y, double W, double H, int32 FontSize, const FLinearColor& Color);
	UImage* MakeImage(UTexture2D* Texture, double X, double Y, double W, double H);

	void Build();
	void BuildGm();
	void Refresh();
	void SendCommand(EBattleCommand Type);
	void Redeem(EElement Element);
	void ChangeLevel(int32 Delta);
	void RestartLevel();

	UBattleSubsystem* GetSubsystem() const;
	ABattleView* GetView() const;

	void BindClick(UButton* Button, TFunction<void()> OnClick);
	// 点了没用的按钮、规则拒绝的操作：棋盘下方弹一条纸条说原因
	void ShowToast(const FString& Message);

	UPROPERTY() TArray<TObjectPtr<UBattleClickHandler>> ClickHandlers;
	UPROPERTY() TArray<TObjectPtr<UObject>> FxHandlers;
	UPROPERTY() TObjectPtr<UImage> ToastPanel;
	UPROPERTY() TObjectPtr<UTextBlock> ToastText;
	float ToastLeft = 0.f;

	UPROPERTY() TObjectPtr<UCanvasPanel> Root;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText;
	UPROPERTY() TObjectPtr<UTextBlock> UnitText;
	UPROPERTY() TObjectPtr<UImage> UnitPanel;
	UPROPERTY() TObjectPtr<UImage> HintPanel;
	UPROPERTY() TArray<TObjectPtr<UImage>> BeltImages;
	UPROPERTY() TArray<TObjectPtr<UImage>> BeltGlows;
	UPROPERTY() TObjectPtr<UImage> BeltStrip;
	UPROPERTY() TObjectPtr<UTextBlock> HintText;
	UPROPERTY() TObjectPtr<UTextBlock> ResultTitle;
	UPROPERTY() TObjectPtr<UTextBlock> ResultText;
	UPROPERTY() TObjectPtr<UButton> ContinueButton;
	UPROPERTY() TObjectPtr<UButton> HomeButton;
	UPROPERTY() TArray<TObjectPtr<UWidget>> WinWidgets;
	UPROPERTY() TArray<TObjectPtr<UWidget>> LoseWidgets;
	UPROPERTY() TArray<TObjectPtr<UImage>> StarImages;
	UPROPERTY() TObjectPtr<UTextBlock> StoneText;
	UPROPERTY() TObjectPtr<UImage> CardIcon;
	UPROPERTY() TObjectPtr<UTextBlock> CardText;
	UPROPERTY() TObjectPtr<UTextBlock> CoinText;
	// 输了按杀敌数给的碎片
	UPROPERTY() TObjectPtr<UTextBlock> LoseCoinText;
	UPROPERTY() TObjectPtr<UTextBlock> ContinueCaption;
	UPROPERTY() TObjectPtr<UTextBlock> RetryCaption;
	UPROPERTY() TObjectPtr<UTextBlock> GmState;
	UPROPERTY() TArray<TObjectPtr<UButton>> BeltButtons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> BeltLabels;
	UPROPERTY() TMap<uint8, TObjectPtr<UButton>> CardButtons;
	UPROPERTY() TObjectPtr<UButton> UndoButton;
	UPROPERTY() TObjectPtr<UButton> UpgradeButton;
	UPROPERTY() TObjectPtr<UButton> RetryButton;
	UPROPERTY() TObjectPtr<UButton> GuideButton;
	UPROPERTY() TObjectPtr<UTextBlock> ContinueLabel;
	UPROPERTY() TArray<TObjectPtr<UButton>> RedeemButtons;
	UPROPERTY() TArray<TObjectPtr<UWidget>> ResultWidgets;
	UPROPERTY() TArray<TObjectPtr<UWidget>> GmWidgets;
	bool bGmOpen = false;
	FVector2D ViewOrigin = FVector2D::ZeroVector;
	FVector2D ViewSize = FVector2D(1, 1);
	bool bBuilt = false;
};
