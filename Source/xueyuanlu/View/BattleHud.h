// 单位头顶的血条、行动条、行动条满时的感叹号和飘字。用 Canvas 画。策划要求游戏里尽量不出现文字，血条上不写数字（2026-11-11）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BattleHud.generated.h"

UCLASS()
class XUEYUANLU_API ABattleHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	UPROPERTY() TObjectPtr<class UTexture2D> ReadyIcon;
	void DrawBars(const FVector& World, double RaiseCells, double HpRatio, double AtbRatio, bool bEnemy, const FString& Label);
};
