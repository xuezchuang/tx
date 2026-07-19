// Copyright Snow. All Rights Reserved.

#include "SnowUMGToolsetModule.h"

#include "IModelContextProtocolModule.h"
#include "IModelContextProtocolTool.h"
#include "Misc/CoreDelegates.h"
#include "SnowRenderWidgetPreviewMCPTool.h"
#include "SnowUMGTools.h"
#include "SnowWidgetPreviewRenderer.h"
#include "ToolsetRegistry/UToolsetRegistry.h"

DEFINE_LOG_CATEGORY(LogSnowUMGToolset);

void FSnowUMGToolsetModule::StartupModule()
{
	FCoreDelegates::OnAllModuleLoadingPhasesComplete.AddRaw(
		this,
		&FSnowUMGToolsetModule::OnAllModuleLoadingPhasesComplete);
	FCoreDelegates::OnPreExit.AddRaw(this, &FSnowUMGToolsetModule::OnPreExit);
}

void FSnowUMGToolsetModule::ShutdownModule()
{
	OnPreExit();
	FCoreDelegates::OnAllModuleLoadingPhasesComplete.RemoveAll(this);
	FCoreDelegates::OnPreExit.RemoveAll(this);
}

void FSnowUMGToolsetModule::OnAllModuleLoadingPhasesComplete()
{
	if (bServicesStarted)
	{
		return;
	}

	bServicesStarted = true;
	UE::SnowUMGToolset::InitializePreviewRenderer();

	UToolsetRegistry::RegisterToolsetClass(USnowUMGTools::StaticClass());
	bToolsetRegistered = UToolsetRegistry::IsToolsetClassRegistered(USnowUMGTools::StaticClass());
	if (!bToolsetRegistered)
	{
		UE_LOG(LogSnowUMGToolset, Error, TEXT("SnowUMGTools failed to register with ToolsetRegistry."));
	}

	RegisterNativeMcpTool();
}

void FSnowUMGToolsetModule::OnPreExit()
{
	if (!bServicesStarted)
	{
		return;
	}

	UnregisterNativeMcpTool();

	if (bToolsetRegistered)
	{
		UToolsetRegistry::UnregisterToolsetClass(USnowUMGTools::StaticClass());
		bToolsetRegistered = false;
	}

	UE::SnowUMGToolset::ShutdownPreviewRenderer();
	bServicesStarted = false;
}

void FSnowUMGToolsetModule::RegisterNativeMcpTool()
{
	IModelContextProtocolModule& McpModule = IModelContextProtocolModule::GetChecked();
	if (!NativePreviewTool.IsValid())
	{
		NativePreviewTool = MakeSnowRenderWidgetPreviewMcpTool();
	}

	const TSharedPtr<IModelContextProtocolTool> ExistingTool =
		McpModule.FindTool(NativePreviewTool->GetName());
	if (!ExistingTool.IsValid())
	{
		if (!McpModule.AddTool(NativePreviewTool.ToSharedRef()))
		{
			UE_LOG(LogSnowUMGToolset, Error, TEXT("Failed to register native MCP tool '%s'."), *NativePreviewTool->GetName());
		}
	}
	else if (ExistingTool.Get() != NativePreviewTool.Get())
	{
		UE_LOG(LogSnowUMGToolset, Error, TEXT("A different native MCP tool already uses the name '%s'."), *NativePreviewTool->GetName());
	}

	if (!RefreshToolsHandle.IsValid())
	{
		RefreshToolsHandle = McpModule.OnRefreshTools().AddRaw(
			this,
			&FSnowUMGToolsetModule::RegisterNativeMcpTool);
	}
}

void FSnowUMGToolsetModule::UnregisterNativeMcpTool()
{
	if (IModelContextProtocolModule* McpModule = IModelContextProtocolModule::Get())
	{
		if (RefreshToolsHandle.IsValid())
		{
			McpModule->OnRefreshTools().Remove(RefreshToolsHandle);
			RefreshToolsHandle.Reset();
		}

		if (NativePreviewTool.IsValid())
		{
			McpModule->RemoveTool(NativePreviewTool.ToSharedRef());
		}
	}

	NativePreviewTool.Reset();
}

IMPLEMENT_MODULE(FSnowUMGToolsetModule, SnowUMGToolset)
