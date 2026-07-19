// Copyright Snow. All Rights Reserved.

#include "SnowUMGTools.h"

#include "Kismet/KismetSystemLibrary.h"
#include "SnowWidgetPreviewRenderer.h"

FSnowWidgetPreviewResult USnowUMGTools::RenderWidgetBlueprintPreview(
	const FString& WidgetBlueprintPath,
	int32 Width,
	int32 Height,
	FString OutputPath,
	bool bExecutePreConstruct)
{
	FSnowWidgetPreviewRequest Request;
	Request.WidgetBlueprintPath = WidgetBlueprintPath;
	Request.Width = Width;
	Request.Height = Height;
	Request.OutputPath = MoveTemp(OutputPath);
	Request.bExecutePreConstruct = bExecutePreConstruct;

	FSnowWidgetPreviewRenderResult RenderResult =
		UE::SnowUMGToolset::RenderWidgetBlueprintPreview(Request);

	FSnowWidgetPreviewResult Result;
	Result.bSuccess = RenderResult.bSuccess;
	Result.WidgetBlueprintPath = RenderResult.WidgetBlueprintPath;
	Result.OutputPath = RenderResult.OutputPath;
	Result.Width = RenderResult.Size.X;
	Result.Height = RenderResult.Size.Y;
	Result.PngByteCount = RenderResult.PngData.Num();
	Result.bExecutedPreConstruct = RenderResult.bSuccess && bExecutePreConstruct;

	if (!RenderResult.bSuccess)
	{
		Result.Message = RenderResult.ErrorMessage;
		UKismetSystemLibrary::RaiseScriptError(FString::Printf(
			TEXT("RenderWidgetBlueprintPreview: %s"),
			*RenderResult.ErrorMessage));
		return Result;
	}

	Result.Message = TEXT("Rendered the current Designer widget tree to an offscreen PNG.");
	return Result;
}
