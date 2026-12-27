// Fill out your copyright notice in the Description page of Project Settings.


#include "Pickup/SpeedPickup.h"

#include "ActorComponent/BuffComponent.h"
#include "Character/BlasterCharacter.h"


// Sets default values
ASpeedPickup::ASpeedPickup()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
}

// Called when the game starts or when spawned
void ASpeedPickup::BeginPlay()
{
	Super::BeginPlay();
	
}

void ASpeedPickup::OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	Super::OnPickupOverlap(OverlappedComponent, OtherActor, OtherComp, OtherBodyIndex, bFromSweep, SweepResult);
	if (ABlasterCharacter* Character = Cast<ABlasterCharacter>(OtherActor))
	{
		if (IsValid(Character->GetBuffComponent()))
		{
			Character->GetBuffComponent()->BuffSpeed(BuffBaseSpeed, BuffCrouchSpeed, BuffSpeedTime);
		}
	}
	Destroy();
}

// Called every frame
void ASpeedPickup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

