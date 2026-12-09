// 鼠标点选：把屏幕点击换算成地面坐标交给 ABattleView。点在界面按钮上的不会走到这里。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BattlePlayerController.generated.h"

class ABattleView;
class UBattleWidget;
class UMetaWidget;

UCLASS()
class XUEYUANLU_API ABattlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABattlePlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	ABattleView* GetView() const { return View; }
	void SetView(ABattleView* InView) { View = InView; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<ABattleView> View;
	UPROPERTY() TObjectPtr<UBattleWidget> Widget;
	UPROPERTY() TObjectPtr<UMetaWidget> MetaWidget;
};
