// Copyright Snow. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "SnowUMGTools.generated.h"

USTRUCT(BlueprintType)
struct FSnowWidgetPreviewResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	FString WidgetBlueprintPath;

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	FString OutputPath;

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	int32 Width = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	int32 Height = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	int32 PngByteCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	bool bExecutedPreConstruct = false;

	UPROPERTY(BlueprintReadOnly, Category = "Snow|UMG")
	FString Message;
};

/**
 * Snow project tools for inspecting and rendering UMG assets.
 * Use these tools when the official UMG ToolSet cannot produce an offscreen visual preview.
 */
UCLASS(BlueprintType)
class USnowUMGTools : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/**
	 * Renders the current Designer widget tree of a Widget Blueprint to a PNG without requiring a visible editor window.
	 * The render uses a dedicated preview world, design-time flags, a transparent background, DPI scale 1, and an exact pixel size.
	 * OutputPath="Auto" writes to Saved/SnowToolsets/UMGPreviews. A relative OutputPath is resolved below Saved.
	 */
	UFUNCTION(meta = (
		AICallable,
		CPP_Default_Width = "1920",
		CPP_Default_Height = "1080",
		CPP_Default_OutputPath = "Auto",
		CPP_Default_bExecutePreConstruct = "true"))
	static FSnowWidgetPreviewResult RenderWidgetBlueprintPreview(
		const FString& WidgetBlueprintPath,
		int32 Width,
		int32 Height,
		FString OutputPath,
		bool bExecutePreConstruct);
};
