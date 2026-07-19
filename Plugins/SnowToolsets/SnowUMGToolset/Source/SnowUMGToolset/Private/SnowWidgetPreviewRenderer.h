// Copyright Snow. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct FSnowWidgetPreviewRequest
{
	FString WidgetBlueprintPath;
	int32 Width = 1920;
	int32 Height = 1080;
	FString OutputPath;
	bool bExecutePreConstruct = true;
};

struct FSnowWidgetPreviewRenderResult
{
	bool bSuccess = false;
	FString WidgetBlueprintPath;
	FString OutputPath;
	FIntPoint Size = FIntPoint::ZeroValue;
	TArray<uint8> PngData;
	FString ErrorMessage;
};

namespace UE::SnowUMGToolset
{
	void InitializePreviewRenderer();
	void ShutdownPreviewRenderer();
	FSnowWidgetPreviewRenderResult RenderWidgetBlueprintPreview(const FSnowWidgetPreviewRequest& Request);
}
