// Fill out your copyright notice in the Description page of Project Settings.


#include "Pickup/ShieldPickup.h"

#include "ActorComponent/BuffComponent.h"
#include "Character/BlasterCharacter.h"


void AShieldPickup::OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                    UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	Super::OnPickupOverlap(OverlappedComponent, OtherActor, OtherComp, OtherBodyIndex, bFromSweep, SweepResult);
	if (ABlasterCharacter* Character = Cast<ABlasterCharacter>(OtherActor))
	{
		if (IsValid(Character->GetBuffComponent()))
		{
			Character->GetBuffComponent()->ReplenishShield(ReplenishShield,ReplenishTime);
		}
	}
	Destroy();
}
