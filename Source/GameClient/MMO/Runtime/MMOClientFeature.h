#pragma once

#include "CoreMinimal.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "UObject/Object.h"
#include "MMOClientFeature.generated.h"

class UMMOClientBusinessSubsystem;

// Extension point for a client business slice. A feature owns registration of
// its commands/reducers/view-model factories, while the runtime owns ordering,
// session reset and availability state.
UCLASS(Abstract, Blueprintable, EditInlineNew)
class GAMECLIENT_API UMMOClientFeature : public UObject
{
	GENERATED_BODY()

public:
	FName GetFeatureId() const { return FeatureId; }
	EMMOClientFeatureScope GetFeatureScope() const { return Scope; }
	const TArray<FName>& GetDependencies() const { return Dependencies; }
	UMMOClientBusinessSubsystem* GetRuntime() const { return Runtime.Get(); }

private:
	friend class UMMOClientBusinessSubsystem;

	bool ActivateInternal(UMMOClientBusinessSubsystem* InRuntime, FString& OutError);
	void DeactivateInternal();
	void ResetInternal(EMMOClientResetReason Reason);

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MMO|Feature")
	FName FeatureId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MMO|Feature")
	EMMOClientFeatureScope Scope = EMMOClientFeatureScope::Character;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MMO|Feature")
	TArray<FName> Dependencies;

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|Feature")
	bool OnActivateFeature(UMMOClientBusinessSubsystem* InRuntime, FString& OutError);
	virtual bool OnActivateFeature_Implementation(UMMOClientBusinessSubsystem* InRuntime, FString& OutError);

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|Feature")
	void OnDeactivateFeature();
	virtual void OnDeactivateFeature_Implementation();

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|Feature")
	void OnResetFeature(EMMOClientResetReason Reason);
	virtual void OnResetFeature_Implementation(EMMOClientResetReason Reason);

private:
	TWeakObjectPtr<UMMOClientBusinessSubsystem> Runtime;
	bool bActive = false;
};
