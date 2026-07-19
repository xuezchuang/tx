// Copyright Snow. All Rights Reserved.

#include "SnowWidgetPreviewRenderer.h"

#include "Blueprint/UserWidget.h"
#include "Engine/StreamableRenderAsset.h"
#include "Engine/Texture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "PreviewScene.h"
#include "Rendering/SlateRenderer.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "SnowUMGToolsetModule.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditorUtils.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectHash.h"

namespace
{
constexpr int32 MaxPreviewDimension = 8192;
constexpr int64 MaxPreviewPixelCount = 16ll * 1024ll * 1024ll;

TUniquePtr<FPreviewScene> GSnowPreviewScene;

FString NormalizeWidgetBlueprintPath(FString Path)
{
	Path.TrimStartAndEndInline();
	Path = FPackageName::ExportTextPathToObjectPath(Path);

	if (Path.EndsWith(TEXT("_C")))
	{
		Path.LeftChopInline(2);
	}

	if (Path.StartsWith(TEXT("/")) && !Path.Contains(TEXT(".")))
	{
		const FString AssetName = FPackageName::GetLongPackageAssetName(Path);
		if (!AssetName.IsEmpty())
		{
			Path += TEXT(".") + AssetName;
		}
	}

	return Path;
}

bool ResolveOutputPath(
	const FString& RequestedOutputPath,
	const UWidgetBlueprint* WidgetBlueprint,
	const FIntPoint Size,
	FString& OutResolvedPath,
	FString& OutErrorMessage)
{
	FString RelativePath = RequestedOutputPath;
	RelativePath.TrimStartAndEndInline();

	if (RelativePath.IsEmpty() || RelativePath.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
	{
		RelativePath = FPaths::Combine(
			TEXT("SnowToolsets"),
			TEXT("UMGPreviews"),
			FString::Printf(
			TEXT("%s_%dx%d.png"),
			*FPaths::MakeValidFileName(WidgetBlueprint->GetName()),
			Size.X,
			Size.Y));
	}
	else if (!FPaths::IsRelative(RelativePath))
	{
		OutErrorMessage = TEXT("OutputPath must be 'Auto', empty, or a relative PNG path below the project Saved directory.");
		return false;
	}

	if (!FPaths::GetExtension(RelativePath).Equals(TEXT("png"), ESearchCase::IgnoreCase))
	{
		RelativePath = FPaths::ChangeExtension(RelativePath, TEXT("png"));
	}

	FString SavedDirectory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
	FPaths::NormalizeDirectoryName(SavedDirectory);

	OutResolvedPath = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(SavedDirectory, RelativePath));
	FPaths::NormalizeFilename(OutResolvedPath);
	if (!FPaths::CollapseRelativeDirectories(OutResolvedPath, true)
		|| !FPaths::IsUnderDirectory(OutResolvedPath, SavedDirectory))
	{
		OutResolvedPath.Reset();
		OutErrorMessage = TEXT("OutputPath must remain below the project Saved directory and cannot contain directory traversal.");
		return false;
	}

	return true;
}

FSnowWidgetPreviewRenderResult MakeRenderError(const FString& ErrorMessage)
{
	FSnowWidgetPreviewRenderResult Result;
	Result.ErrorMessage = ErrorMessage;
	return Result;
}

void WaitForWidgetTextures(UUserWidget* PreviewWidget)
{
	TArray<UObject*> WidgetObjects;
	WidgetObjects.Add(PreviewWidget);
	GetObjectsWithOuter(
		PreviewWidget,
		WidgetObjects,
		EGetObjectsFlags::IncludeNestedObjects,
		RF_ClassDefaultObject | RF_ArchetypeObject);

	TSet<UTexture*> ReferencedTextures;
	for (UObject* WidgetObject : WidgetObjects)
	{
		if (!IsValid(WidgetObject))
		{
			continue;
		}

		TArray<UObject*> DirectReferences;
		FReferenceFinder ReferenceFinder(
			DirectReferences,
			nullptr,
			false,
			true,
			false,
			false);
		ReferenceFinder.FindReferences(WidgetObject);

		for (UObject* ReferencedObject : DirectReferences)
		{
			if (UTexture* Texture = Cast<UTexture>(ReferencedObject))
			{
				ReferencedTextures.Add(Texture);
			}
		}
	}

	for (UTexture* Texture : ReferencedTextures)
	{
		Texture->BlockOnAnyAsyncBuild();
		Texture->SetForceMipLevelsToBeResident(5.0f);
		Texture->WaitForStreaming(
			UStreamableRenderAsset::ETickStreamingFlags::SendCompletionEvents);
	}
	FlushRenderingCommands();
}
}

namespace UE::SnowUMGToolset
{
void InitializePreviewRenderer()
{
	if (GSnowPreviewScene.IsValid())
	{
		return;
	}

	if (!IsInGameThread())
	{
		UE_LOG(LogSnowUMGToolset, Error, TEXT("Cannot initialize the preview renderer outside the game thread."));
		return;
	}

	FPreviewScene::ConstructionValues ConstructionValues;
	ConstructionValues
		.SetCreateDefaultLighting(false)
		.SetCreatePhysicsScene(false)
		.SetForceMipsResident(false)
		.SetTransactional(false)
		.AllowAudioPlayback(false)
		.ShouldSimulatePhysics(false);

	GSnowPreviewScene = MakeUnique<FPreviewScene>(ConstructionValues);
	if (UWorld* PreviewWorld = GSnowPreviewScene->GetWorld())
	{
		PreviewWorld->SetBegunPlay(false);
	}
}

void ShutdownPreviewRenderer()
{
	if (!GSnowPreviewScene.IsValid())
	{
		return;
	}

	if (!IsInGameThread())
	{
		UE_LOG(LogSnowUMGToolset, Warning, TEXT("Skipping preview renderer shutdown outside the game thread."));
		return;
	}

	GSnowPreviewScene.Reset();
}

FSnowWidgetPreviewRenderResult RenderWidgetBlueprintPreview(const FSnowWidgetPreviewRequest& Request)
{
	if (!IsInGameThread())
	{
		return MakeRenderError(TEXT("RenderWidgetBlueprintPreview must execute on the Unreal game thread."));
	}

	if (!FApp::CanEverRender())
	{
		return MakeRenderError(TEXT("This Unreal process cannot render (for example, it may be running with NullRHI or as a commandlet)."));
	}

	if (!FSlateApplication::IsInitialized() || FSlateApplication::Get().GetRenderer() == nullptr)
	{
		return MakeRenderError(TEXT("Slate or its renderer is not initialized."));
	}

	if (Request.Width < 1 || Request.Height < 1
		|| Request.Width > MaxPreviewDimension || Request.Height > MaxPreviewDimension)
	{
		return MakeRenderError(FString::Printf(
			TEXT("Width and Height must each be between 1 and %d pixels."),
			MaxPreviewDimension));
	}

	const int64 PixelCount = static_cast<int64>(Request.Width) * static_cast<int64>(Request.Height);
	if (PixelCount > MaxPreviewPixelCount)
	{
		return MakeRenderError(FString::Printf(
			TEXT("Requested preview contains %lld pixels; the limit is %lld pixels."),
			PixelCount,
			MaxPreviewPixelCount));
	}

	const FString ObjectPath = NormalizeWidgetBlueprintPath(Request.WidgetBlueprintPath);
	UWidgetBlueprint* WidgetBlueprint = LoadObject<UWidgetBlueprint>(nullptr, *ObjectPath);
	if (!IsValid(WidgetBlueprint))
	{
		return MakeRenderError(FString::Printf(
			TEXT("Unable to load a Widget Blueprint from '%s'. Use a /Game package path or object path."),
			*Request.WidgetBlueprintPath));
	}

	if (!IsValid(WidgetBlueprint->GeneratedClass)
		|| WidgetBlueprint->bBeingCompiled
		|| WidgetBlueprint->GeneratedClass->HasAnyClassFlags(CLASS_Deprecated | CLASS_Abstract)
		|| !WidgetBlueprint->GeneratedClass->IsChildOf(UUserWidget::StaticClass()))
	{
		return MakeRenderError(FString::Printf(
			TEXT("Widget Blueprint '%s' does not currently have a renderable generated UUserWidget class."),
			*WidgetBlueprint->GetPathName()));
	}

	FString OutputPath;
	FString OutputPathError;
	if (!ResolveOutputPath(
		Request.OutputPath,
		WidgetBlueprint,
		FIntPoint(Request.Width, Request.Height),
		OutputPath,
		OutputPathError))
	{
		return MakeRenderError(OutputPathError);
	}

	InitializePreviewRenderer();
	if (!GSnowPreviewScene.IsValid() || !IsValid(GSnowPreviewScene->GetWorld()))
	{
		return MakeRenderError(TEXT("The dedicated UMG preview world could not be initialized."));
	}

	EWidgetDesignFlags DesignerFlags = EWidgetDesignFlags::Designing;
	if (Request.bExecutePreConstruct)
	{
		DesignerFlags |= EWidgetDesignFlags::ExecutePreConstruct;
	}

	UUserWidget* PreviewWidget = FWidgetBlueprintEditorUtils::CreateUserWidgetFromBlueprint(
		GSnowPreviewScene->GetWorld(),
		WidgetBlueprint,
		FWidgetBlueprintEditorUtils::FCreateWidgetFromBlueprintParams{DesignerFlags, nullptr});
	if (!IsValid(PreviewWidget))
	{
		return MakeRenderError(FString::Printf(
			TEXT("Failed to create a Designer preview instance for '%s'."),
			*WidgetBlueprint->GetPathName()));
	}

	UTextureRenderTarget2D* RenderTarget = nullptr;
	FWidgetRenderer* WidgetRenderer = nullptr;
	TSharedPtr<SWidget> SlateWidget;

	ON_SCOPE_EXIT
	{
		SlateWidget.Reset();

		if (WidgetRenderer != nullptr)
		{
			BeginCleanup(WidgetRenderer);
			WidgetRenderer = nullptr;
			FlushRenderingCommands();
		}

		if (RenderTarget != nullptr)
		{
			RenderTarget->ReleaseResource();
			FlushRenderingCommands();
			RenderTarget->MarkAsGarbage();
		}

		FWidgetBlueprintEditorUtils::DestroyUserWidget(PreviewWidget);
	};

	RenderTarget = FWidgetRenderer::CreateTargetFor(
		FVector2D(Request.Width, Request.Height),
		TF_Bilinear,
		true);
	if (!IsValid(RenderTarget))
	{
		return MakeRenderError(TEXT("Failed to allocate a transient render target."));
	}

	WidgetRenderer = new FWidgetRenderer(true, true);
	SlateWidget = PreviewWidget->TakeWidget();
	if (!SlateWidget.IsValid())
	{
		return MakeRenderError(TEXT("The preview widget did not create a Slate widget."));
	}
	WaitForWidgetTextures(PreviewWidget);

	// Some brush bindings resolve only during paint. Warm the Slate tree once, then
	// re-scan and wait for any newly exposed textures before the final capture pass.
	for (int32 PaintPass = 0; PaintPass < 2; ++PaintPass)
	{
		WidgetRenderer->DrawWidget(
			RenderTarget,
			SlateWidget.ToSharedRef(),
			1.0f,
			FVector2D(Request.Width, Request.Height),
			0.0f,
			false);
		FlushRenderingCommands();

		if (PaintPass == 0)
		{
			WaitForWidgetTextures(PreviewWidget);
		}
	}

	FImage RenderedImage;
	if (!FImageUtils::GetRenderTargetImage(RenderTarget, RenderedImage))
	{
		return MakeRenderError(TEXT("Failed to read pixels from the UMG render target."));
	}

	TArray64<uint8> PngData64;
	if (!FImageUtils::CompressImage(PngData64, TEXT("png"), RenderedImage) || PngData64.IsEmpty())
	{
		return MakeRenderError(TEXT("Failed to encode the rendered UMG preview as PNG."));
	}

	if (PngData64.Num() > MAX_int32)
	{
		return MakeRenderError(TEXT("The encoded PNG is too large to return through MCP."));
	}

	const FIntPoint RenderedSize(RenderedImage.SizeX, RenderedImage.SizeY);
	const FString OutputDirectory = FPaths::GetPath(OutputPath);
	if (!OutputDirectory.IsEmpty()
		&& !IFileManager::Get().DirectoryExists(*OutputDirectory)
		&& !IFileManager::Get().MakeDirectory(*OutputDirectory, true))
	{
		return MakeRenderError(FString::Printf(
			TEXT("Failed to create output directory '%s'."),
			*OutputDirectory));
	}

	if (!FFileHelper::SaveArrayToFile(PngData64, *OutputPath))
	{
		return MakeRenderError(FString::Printf(
			TEXT("Failed to save the rendered PNG to '%s'."),
			*OutputPath));
	}

	FSnowWidgetPreviewRenderResult Result;
	Result.bSuccess = true;
	Result.WidgetBlueprintPath = WidgetBlueprint->GetPathName();
	Result.OutputPath = OutputPath;
	Result.Size = RenderedSize;
	Result.PngData.SetNumUninitialized(static_cast<int32>(PngData64.Num()));
	FMemory::Memcpy(Result.PngData.GetData(), PngData64.GetData(), PngData64.Num());
	return Result;
}
}
