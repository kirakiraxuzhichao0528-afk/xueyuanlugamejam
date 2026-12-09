// 开发用：命令行带 -DevShot=<秒> 时，等到时间截一张图后退出。用来在无窗口模式下核对画面。
// 再带 -DevCmds="命令1;命令2" 时，截图前 DevCmdsBefore 秒执行这些控制台命令（那时单位已经生成，可以核对点选）。

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DevShotSubsystem.generated.h"

UCLASS()
class XUEYUANLU_API UDevShotSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	bool Tick(float DeltaTime);

	FTSTicker::FDelegateHandle TickHandle;
	float Remaining = -1.f;
	bool bShotTaken = false;
	FString DevCmds;
	bool bCmdsRun = false;
	float ExitDelay = 1.5f;
};
