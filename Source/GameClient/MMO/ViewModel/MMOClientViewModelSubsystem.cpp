#include "MMO/ViewModel/MMOClientViewModelSubsystem.h"

#include "MMO/ViewModel/MMOClientViewModel.h"

#include "Engine/LocalPlayer.h"

void UMMOClientViewModelSubsystem::Deinitialize()
{
	DeactivateAllViewModels();
	ViewModels.Reset();
	Super::Deinitialize();
}

UMMOClientViewModel* UMMOClientViewModelSubsystem::GetOrCreateViewModel(
	TSubclassOf<UMMOClientViewModel> ViewModelClass)
{
	if (bDeactivatingAll) return nullptr;
	UClass* Class = ViewModelClass.Get();
	if (!Class || Class->HasAnyClassFlags(CLASS_Abstract)) return nullptr;
	for (UMMOClientViewModel* Existing : ViewModels)
	{
		if (Existing && Existing->GetClass() == Class) return Existing;
	}

	UMMOClientViewModel* ViewModel = NewObject<UMMOClientViewModel>(this, Class);
	if (!ViewModel) return nullptr;
	ViewModel->InitializeInternal(GetLocalPlayer());
	ViewModels.Add(ViewModel);
	return ViewModel;
}

UMMOClientViewModel* UMMOClientViewModelSubsystem::ActivateViewModel(
	TSubclassOf<UMMOClientViewModel> ViewModelClass)
{
	UMMOClientViewModel* ViewModel = GetOrCreateViewModel(ViewModelClass);
	if (ViewModel) ViewModel->Activate();
	return ViewModel;
}

void UMMOClientViewModelSubsystem::DeactivateAllViewModels()
{
	if (bDeactivatingAll) return;
	TGuardValue<bool> LifecycleGuard(bDeactivatingAll, true);
	const TArray<TObjectPtr<UMMOClientViewModel>> ViewModelsToDeactivate = ViewModels;
	for (UMMOClientViewModel* ViewModel : ViewModelsToDeactivate)
	{
		if (ViewModel) ViewModel->Deactivate();
	}
}
