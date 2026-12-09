#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WhiteboxGameMode.generated.h"

UCLASS()
class XUEYUANLU_API AWhiteboxGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWhiteboxGameMode();

	// 搭战场，把流程交给局外系统。命令行 -CatLevel=b5 -CatSeed=42 可以直接进某一关。
	virtual void StartPlay() override;
};
