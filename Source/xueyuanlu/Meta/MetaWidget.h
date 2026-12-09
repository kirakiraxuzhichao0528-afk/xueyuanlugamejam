// 局外界面：标题页、剧情、主页、地图、成长树、图鉴、选卡、GM，以及叠在最上面的设置页。除 GM（只在开发版）外都用美术图和霞鹜文楷。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleTypes.h"
#include "View/BattleArt.h"
#include "MetaWidget.generated.h"

class UBattleClickHandler;
class UButton;
class UCanvasPanel;
class UImage;
class UTexture2D;
class UMetaSubsystem;
class UTextBlock;

// 滑条的数值变化也是动态多播，同样用转发对象
UCLASS()
class UMetaFloatHandler : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void(float)> Handler;

	UFUNCTION() void Run(float Value) { if (Handler) { Handler(Value); } }
};

struct FMetaLine
{
	FVector2D A;
	FVector2D B;
	FLinearColor Color;
	float Thickness = 2.f;
};

UCLASS()
class XUEYUANLU_API UMetaWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;

private:
	UMetaSubsystem* GetMeta() const;
	void Rebuild();

	void BuildTitle();
	void BuildMovie();
	void BuildStory();
	void BuildHome();
	void BuildMap();
	void BuildTree();
	void BuildCodex();
	void BuildBook();
	void BuildDeck();
	void BuildGm();
	void BuildSettings();

	// 美术图：Rect 是屏幕比例（0~1）
	UImage* AddArtImage(FName Id, const FVector2D& Pos, const FVector2D& Size);
	UButton* AddArtButton(FName Id, const FVector2D& Pos, const FVector2D& Size, TFunction<void()> OnClick, bool bEnabled);

	void AddBackground(const FLinearColor& Color);
	UTextBlock* AddText(double X, double Y, double W, double H, const FString& Text, int32 Size, const FLinearColor& Color, bool bCenter = false);
	UButton* AddButton(double X, double Y, double W, double H, const FString& Label, const FLinearColor& Color, TFunction<void()> OnClick, bool bEnabled = true, int32 FontSize = 13);
	void AddBox(double X, double Y, double W, double H, const FLinearColor& Color);
	void AddHeader(const FString& Title);
	// 剧情字体（霞鹜文楷），读不到字体时退回默认字体
	FSlateFontInfo StoryFont(int32 Size);
	UTextBlock* AddStoryText(double X, double Y, double W, double H, const FString& Text, int32 Size, const FLinearColor& Color, bool bCenter = false);
	// 带阴影的字，写在深色美术图上
	UTextBlock* AddShadowText(double X, double Y, double W, double H, const FString& Text, int32 Size, const FLinearColor& Color, bool bCenter = false);
	UImage* AddTextureImage(UTexture2D* Texture, double X, double Y, double W, double H);
	// 碎片图标加数量
	void AddCoinBadge(double X, double Y);
	// 点了暂时用不了的东西：底部弹一条纸条说原因
	void ShowToast(const FString& Message);
	void BuildToast();

	UPROPERTY() TObjectPtr<UCanvasPanel> Root;
	// 标题页的标题字，上下浮动
	UPROPERTY() TObjectPtr<UImage> TitleLogo;
	// 地图上可去节点头顶的箭头，上下跳
	UPROPERTY() TArray<TObjectPtr<UImage>> MapPointers;
	float MapAge = 0.f;
	// 成长树当前看的是哪条线
	int32 TreeBranch = 0;
	float TitleAge = 0.f;
	UPROPERTY() TArray<TObjectPtr<UBattleClickHandler>> ClickHandlers;
	UPROPERTY() TArray<TObjectPtr<UMetaFloatHandler>> FloatHandlers;
	UPROPERTY() TArray<TObjectPtr<UObject>> FxHandlers;
	UPROPERTY() TObjectPtr<UImage> ToastPanel;
	UPROPERTY() TObjectPtr<UTextBlock> ToastText;
	FString ToastMessage;
	float ToastLeft = 0.f;
	// 设置页的重置存档：点一次先提示，提示还在时再点一次才删
	float ResetArmedUntil = -1.f;
	TMap<FName, FUiRect> Ui;
	TArray<FMetaLine> Lines;
	FDelegateHandle ScreenHandle;
};
