#include "WeightComponent.h"

#include "GameFramework/Actor.h"
#include "InventoryComponent.h"
#include "Net/UnrealNetwork.h"

UWeightComponent::UWeightComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UWeightComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		InventoryComp = Owner->FindComponentByClass<UInventoryComponent>();
	}

	if (InventoryComp && GetOwnerRole() == ROLE_Authority)
	{
		InventoryComp->OnInventoryChanged.AddDynamic(this, &UWeightComponent::HandleInventoryChanged);
		RefreshWeight();
	}
}

void UWeightComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UWeightComponent, CurrentWeight);
}

void UWeightComponent::RefreshWeight()
{
	if (GetOwnerRole() != ROLE_Authority || !InventoryComp)
	{
		return;
	}

	float Total = 0.f;
	for (const FInventoryEntry& Entry : InventoryComp->GetItems())
	{
		Total += LookupItemWeight(Entry.ItemID) * Entry.Quantity;
	}

	SetCurrentWeight(Total);
}

void UWeightComponent::HandleInventoryChanged()
{
	RefreshWeight();
}

float UWeightComponent::LookupItemWeight(FName ItemID) const
{
	if (!ItemWeightTable)
	{
		return 0.f;
	}

	if (const FItemWeightRow* Row = ItemWeightTable->FindRow<FItemWeightRow>(ItemID, TEXT("WeightComponent")))
	{
		return Row->Weight;
	}

	return 0.f;
}

void UWeightComponent::SetCurrentWeight(float NewWeight)
{
	const float OldWeight = CurrentWeight;
	CurrentWeight = FMath::Max(NewWeight, 0.f);

	if (!FMath::IsNearlyEqual(OldWeight, CurrentWeight))
	{
		BroadcastWeightState();
	}
}

void UWeightComponent::OnRep_CurrentWeight()
{
	BroadcastWeightState();
}

void UWeightComponent::BroadcastWeightState()
{
	OnWeightChanged.Broadcast(CurrentWeight, MaxCarryWeight);

	const bool bNowOverEncumbered = IsOverEncumbered();
	if (bNowOverEncumbered != bWasOverEncumbered)
	{
		bWasOverEncumbered = bNowOverEncumbered;
		OnEncumbranceStateChanged.Broadcast(bNowOverEncumbered);
	}
}

float UWeightComponent::GetSpeedMultiplier() const
{
	const float Percent = FMath::Clamp(GetEncumbrancePercent(), 0.f, 1.f);

	if (SpeedMultiplierCurve)
	{
		return SpeedMultiplierCurve->GetFloatValue(Percent);
	}

	return FMath::Lerp(1.f, SpeedMultiplierFloor, Percent);
}

float UWeightComponent::GetStaminaDrainMultiplier() const
{
	const float Percent = FMath::Clamp(GetEncumbrancePercent(), 0.f, 1.f);

	if (StaminaDrainMultiplierCurve)
	{
		return StaminaDrainMultiplierCurve->GetFloatValue(Percent);
	}

	return FMath::Lerp(1.f, StaminaDrainMultiplierCeiling, Percent);
}
