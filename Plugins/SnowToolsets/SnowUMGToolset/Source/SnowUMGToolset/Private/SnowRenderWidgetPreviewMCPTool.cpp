// Copyright Snow. All Rights Reserved.

#include "SnowRenderWidgetPreviewMCPTool.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "IModelContextProtocolTool.h"
#include "ModelContextProtocolToolResults.h"
#include "SnowWidgetPreviewRenderer.h"

namespace
{
TSharedRef<FJsonObject> MakeStringProperty(const FString& Description, const FString* DefaultValue = nullptr)
{
	TSharedRef<FJsonObject> Property = MakeShared<FJsonObject>();
	Property->SetStringField(TEXT("type"), TEXT("string"));
	Property->SetStringField(TEXT("description"), Description);
	if (DefaultValue != nullptr)
	{
		Property->SetStringField(TEXT("default"), *DefaultValue);
	}
	return Property;
}

TSharedRef<FJsonObject> MakeIntegerProperty(const FString& Description, int32 DefaultValue)
{
	TSharedRef<FJsonObject> Property = MakeShared<FJsonObject>();
	Property->SetStringField(TEXT("type"), TEXT("integer"));
	Property->SetStringField(TEXT("description"), Description);
	Property->SetNumberField(TEXT("minimum"), 1);
	Property->SetNumberField(TEXT("maximum"), 8192);
	Property->SetNumberField(TEXT("default"), DefaultValue);
	return Property;
}

TSharedRef<FJsonObject> MakeBooleanProperty(const FString& Description, bool DefaultValue)
{
	TSharedRef<FJsonObject> Property = MakeShared<FJsonObject>();
	Property->SetStringField(TEXT("type"), TEXT("boolean"));
	Property->SetStringField(TEXT("description"), Description);
	Property->SetBoolField(TEXT("default"), DefaultValue);
	return Property;
}

class FSnowRenderWidgetPreviewMcpTool final : public IModelContextProtocolTool
{
public:
	virtual FString GetName() const override
	{
		return TEXT("snow_render_widget_blueprint_preview");
	}

	virtual FString GetDescription() const override
	{
		return TEXT("Renders the current Designer tree of an Unreal Widget Blueprint offscreen, saves a PNG, and returns a native MCP image content block. Use this for visual UMG verification without relying on a visible editor window.");
	}

	virtual TSharedPtr<FJsonObject> GetInputJsonSchema() const override
	{
		TSharedRef<FJsonObject> Properties = MakeShared<FJsonObject>();
		Properties->SetObjectField(
			TEXT("widgetBlueprintPath"),
			MakeStringProperty(TEXT("Widget Blueprint package or object path, for example /Game/UI/WBP_Menu.")));
		Properties->SetObjectField(
			TEXT("width"),
			MakeIntegerProperty(TEXT("Exact output width in pixels."), 1920));
		Properties->SetObjectField(
			TEXT("height"),
			MakeIntegerProperty(TEXT("Exact output height in pixels."), 1080));

		const FString EmptyDefault;
		Properties->SetObjectField(
			TEXT("outputPath"),
			MakeStringProperty(
				TEXT("Optional PNG path relative to the project Saved directory. Empty or Auto uses Saved/SnowToolsets/UMGPreviews."),
				&EmptyDefault));
		Properties->SetObjectField(
			TEXT("executePreConstruct"),
			MakeBooleanProperty(TEXT("Execute design-time PreConstruct while creating the preview."), true));

		TSharedRef<FJsonObject> Schema = MakeShared<FJsonObject>();
		Schema->SetStringField(TEXT("type"), TEXT("object"));
		Schema->SetObjectField(TEXT("properties"), Properties);
		Schema->SetBoolField(TEXT("additionalProperties"), false);

		TArray<TSharedPtr<FJsonValue>> Required;
		Required.Add(MakeShared<FJsonValueString>(TEXT("widgetBlueprintPath")));
		Schema->SetArrayField(TEXT("required"), Required);
		return Schema;
	}

	virtual FModelContextProtocolToolResult Run(const TSharedPtr<FJsonObject>& Params) override
	{
		if (!Params.IsValid())
		{
			return UE::ModelContextProtocol::MakeErrorResult(TEXT("Parameters are required."));
		}

		FSnowWidgetPreviewRequest Request;
		if (!Params->TryGetStringField(TEXT("widgetBlueprintPath"), Request.WidgetBlueprintPath)
			|| Request.WidgetBlueprintPath.IsEmpty())
		{
			return UE::ModelContextProtocol::MakeErrorResult(TEXT("widgetBlueprintPath is required."));
		}

		double NumericValue = 0.0;
		if (Params->HasField(TEXT("width")))
		{
			if (!Params->TryGetNumberField(TEXT("width"), NumericValue)
				|| !FMath::IsFinite(NumericValue)
				|| NumericValue != FMath::TruncToDouble(NumericValue)
				|| NumericValue < 1.0
				|| NumericValue > 8192.0)
			{
				return UE::ModelContextProtocol::MakeErrorResult(
					TEXT("width must be an integer between 1 and 8192."));
			}
			Request.Width = static_cast<int32>(NumericValue);
		}
		if (Params->HasField(TEXT("height")))
		{
			if (!Params->TryGetNumberField(TEXT("height"), NumericValue)
				|| !FMath::IsFinite(NumericValue)
				|| NumericValue != FMath::TruncToDouble(NumericValue)
				|| NumericValue < 1.0
				|| NumericValue > 8192.0)
			{
				return UE::ModelContextProtocol::MakeErrorResult(
					TEXT("height must be an integer between 1 and 8192."));
			}
			Request.Height = static_cast<int32>(NumericValue);
		}
		if (Params->HasField(TEXT("outputPath"))
			&& !Params->TryGetStringField(TEXT("outputPath"), Request.OutputPath))
		{
			return UE::ModelContextProtocol::MakeErrorResult(TEXT("outputPath must be a string."));
		}
		if (Params->HasField(TEXT("executePreConstruct"))
			&& !Params->TryGetBoolField(TEXT("executePreConstruct"), Request.bExecutePreConstruct))
		{
			return UE::ModelContextProtocol::MakeErrorResult(TEXT("executePreConstruct must be a boolean."));
		}

		FSnowWidgetPreviewRenderResult RenderResult =
			UE::SnowUMGToolset::RenderWidgetBlueprintPreview(Request);
		if (!RenderResult.bSuccess)
		{
			return UE::ModelContextProtocol::MakeErrorResult(RenderResult.ErrorMessage);
		}

		FModelContextProtocolToolResult Result = UE::ModelContextProtocol::MakeImageResult(
			TEXT("image/png"),
			TArrayView<uint8>(RenderResult.PngData.GetData(), RenderResult.PngData.Num()));

		TArray<TSharedPtr<FJsonValue>> Content = Result.JsonObject->GetArrayField(TEXT("content"));
		const FString Summary = FString::Printf(
			TEXT("Saved PNG: %s (%dx%d, %d bytes)"),
			*RenderResult.OutputPath,
			RenderResult.Size.X,
			RenderResult.Size.Y,
			RenderResult.PngData.Num());
		Content.Insert(
			MakeShared<FJsonValueObject>(UE::ModelContextProtocol::MakeTextContentObject(Summary)),
			0);
		Result.JsonObject->SetArrayField(TEXT("content"), Content);
		return Result;
	}
};
}

TSharedRef<IModelContextProtocolTool> MakeSnowRenderWidgetPreviewMcpTool()
{
	return MakeShared<FSnowRenderWidgetPreviewMcpTool>();
}
