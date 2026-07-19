// Copyright Snow. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

struct IModelContextProtocolTool;

DECLARE_LOG_CATEGORY_EXTERN(LogSnowUMGToolset, Log, All);

class FSnowUMGToolsetModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void OnAllModuleLoadingPhasesComplete();
	void OnPreExit();
	void RegisterNativeMcpTool();
	void UnregisterNativeMcpTool();

	TSharedPtr<IModelContextProtocolTool> NativePreviewTool;
	FDelegateHandle RefreshToolsHandle;
	bool bToolsetRegistered = false;
	bool bServicesStarted = false;
};
