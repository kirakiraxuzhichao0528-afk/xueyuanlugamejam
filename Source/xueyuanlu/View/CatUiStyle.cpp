#include "View/CatUiStyle.h"

#include "Components/Button.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif

namespace CatUi
{
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(0x3A, 0x2E, 0x28));
	const FLinearColor Accent = FLinearColor::FromSRGBColor(FColor(0xB5, 0x56, 0x2E));
	const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(0x8C, 0x7B, 0x68));
	const FLinearColor PaperText = FLinearColor::FromSRGBColor(FColor(0xF3, 0xEC, 0xDD));

	FSlateFontInfo Font(int32 Size)
	{
		// IPix 中文像素字体（和 taptap 项目同一份，taptap 决策 U3 已确认可商用），放在 Content/Fonts，运行时直接读 ttf；
		// IPix 缺空格、全角冒号、星星等字，缺的字用引擎自带的 DroidSansFallback 补（照 taptap 的 GreyboxHUD）。
		// 不导成 UE 字体资产：命令行导入字体会因为没有界面崩掉。打包靠 DefaultGame.ini 的 DirectoriesToAlwaysStageAsUFS 带上。
		static TSharedPtr<FStandaloneCompositeFont> Composite;
		if (!Composite.IsValid())
		{
			const FString Path = FPaths::ProjectContentDir() / TEXT("Fonts/IPix.ttf");
			if (!IFileManager::Get().FileExists(*Path))
			{
				UE_LOG(LogTemp, Warning, TEXT("界面字体缺失：%s"), *Path);
				return FCoreStyle::GetDefaultFontStyle("Regular", Size);
			}
			Composite = MakeShared<FStandaloneCompositeFont>(TEXT("Regular"), Path, EFontHinting::None, EFontLoadingPolicy::LazyLoad);
			const FString Fallback = FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf");
			Composite->FallbackTypeface.Typeface.AppendFont(TEXT("Regular"), Fallback, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		// 像素字在 12 像素的整数倍最清楚：调用方给的字号（磅）先换成 1080p 下的像素，取最近的 12 的倍数，最小 24 像素，再换回磅
		const int32 Pixels = FMath::Max(24, FMath::RoundToInt32(Size * 4.f / 3.f / 12.f) * 12);
		return FSlateFontInfo(StaticCastSharedPtr<const FCompositeFont>(Composite), Pixels * 0.75f);
	}

	UTexture2D* Texture(const TCHAR* Folder, const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/%s/T_%s.T_%s"), Folder, *Name, *Name);
		UTexture2D* Loaded = LoadObject<UTexture2D>(nullptr, *Path);
#if WITH_EDITOR
		if (Loaded)
		{
			UTexture* const Pending[] = { Loaded };
			FTextureCompilingManager::Get().FinishCompilation(Pending);
		}
#endif
		return Loaded;
	}

	FButtonStyle ImageButton(UTexture2D* Image)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Image);
		Brush.DrawAs = Image ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
		FButtonStyle Style;
		Brush.TintColor = FLinearColor::White;
		Style.SetNormal(Brush);
		Brush.TintColor = FLinearColor(1.15f, 1.12f, 1.05f, 1.f);
		Style.SetHovered(Brush);
		Brush.TintColor = FLinearColor(0.82f, 0.8f, 0.76f, 1.f);
		Style.SetPressed(Brush);
		Brush.TintColor = FLinearColor(0.5f, 0.5f, 0.5f, 0.75f);
		Style.SetDisabled(Brush);
		Style.SetNormalPadding(FMargin(0.f));
		Style.SetPressedPadding(FMargin(0.f));
		return Style;
	}

	FButtonStyle PaperButton()
	{
		return ImageButton(Texture(TEXT("UI"), TEXT("StoryCaption")));
	}

	UCatButtonFx* AddFx(UButton* Button, UObject* Outer)
	{
		if (!Button)
		{
			return nullptr;
		}
		UCatButtonFx* Fx = NewObject<UCatButtonFx>(Outer);
		Fx->Target = Button;
		Button->OnHovered.AddDynamic(Fx, &UCatButtonFx::Hovered);
		Button->OnUnhovered.AddDynamic(Fx, &UCatButtonFx::Unhovered);
		Button->OnPressed.AddDynamic(Fx, &UCatButtonFx::Pressed);
		Button->OnReleased.AddDynamic(Fx, &UCatButtonFx::Released);
		return Fx;
	}

	FButtonStyle EmptyButton()
	{
		FSlateBrush Empty;
		Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
		FButtonStyle Style;
		Style.SetNormal(Empty);
		Style.SetHovered(Empty);
		Style.SetPressed(Empty);
		Style.SetDisabled(Empty);
		return Style;
	}
}

namespace
{
	const double HoverScale = 1.05;
	const double PressScale = 0.94;
}

void UCatButtonFx::Hovered()
{
	if (UWidget* Widget = Target.Get())
	{
		if (!bHover)
		{
			Base = Widget->GetRenderTransform().Scale;
			bHover = true;
		}
		Widget->SetRenderScale(Base * HoverScale);
	}
}

void UCatButtonFx::Unhovered()
{
	if (UWidget* Widget = Target.Get())
	{
		bHover = false;
		Widget->SetRenderScale(Base);
	}
}

void UCatButtonFx::Pressed()
{
	if (UWidget* Widget = Target.Get())
	{
		if (!bHover)
		{
			Base = Widget->GetRenderTransform().Scale;
		}
		Widget->SetRenderScale(Base * PressScale);
	}
}

void UCatButtonFx::Released()
{
	if (UWidget* Widget = Target.Get())
	{
		Widget->SetRenderScale(bHover ? Base * HoverScale : Base);
	}
}
