#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "MMOClientViewModelSubsystem.generated.h"

class UMMOClientViewModel;

UCLASS()
class GAMECLIENT_API UMMOClientViewModelSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	UMMOClientViewModel* GetOrCreateViewModel(
		TSubclassOf<UMMOClientViewModel> ViewModelClass);

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	UMMOClientViewModel* ActivateViewModel(
		TSubclassOf<UMMOClientViewModel> ViewModelClass);

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	void DeactivateAllViewModels();

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMMOClientViewModel>> ViewModels;

	bool bDeactivatingAll = false;
};
