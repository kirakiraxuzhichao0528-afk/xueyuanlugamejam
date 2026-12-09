// 界面统一风格：IPix 像素字体、纸张按钮、墨色配色、按钮的悬停按下反馈，以及按名字读界面贴图。局外界面和战斗界面共用。

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateTypes.h"
#include "UObject/Object.h"
#include "CatUiStyle.generated.h"

class UButton;
class UTexture2D;
class UWidget;

// 按钮的手感：悬停稍微放大，按下缩小，松开弹回。按钮的点击事件是动态多播，所以要一个 UObject 来接。
UCLASS()
class UCatButtonFx : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UWidget> Target;

	UFUNCTION() void Hovered();
	UFUNCTION() void Unhovered();
	UFUNCTION() void Pressed();
	UFUNCTION() void Released();

private:
	FVector2D Base = FVector2D(1.0, 1.0);
	bool bHover = false;
};

namespace CatUi
{
	// 配色：墨色正文、橙棕标题、浅棕提示
	extern const FLinearColor Ink;
	extern const FLinearColor Accent;
	extern const FLinearColor Muted;
	extern const FLinearColor PaperText; // 深色背景上的字

	// IPix 像素字体，缺字用 DroidSansFallback 补；字号会对齐到 1080p 下 12 像素的整数倍（最小 24 像素）
	FSlateFontInfo Font(int32 Size);

	// /Game/Art/<Folder>/T_<Name>；编辑器里等后台编译完，读到的尺寸才是真的
	UTexture2D* Texture(const TCHAR* Folder, const FString& Name);

	// 撕边纸条做底的按钮（StoryCaption 图），悬停变亮、按下变暗、禁用变灰
	FButtonStyle PaperButton();
	// 用一张图做按钮
	FButtonStyle ImageButton(UTexture2D* Texture);
	// 什么都不画的按钮（整块点击区域）
	FButtonStyle EmptyButton();

	// 给按钮挂上悬停按下的缩放反馈；返回的对象要由调用方的 UPROPERTY 数组持有
	UCatButtonFx* AddFx(UButton* Button, UObject* Outer);

	// 提示条显示多久（秒）
	constexpr float ToastSeconds = 1.8f;
}
