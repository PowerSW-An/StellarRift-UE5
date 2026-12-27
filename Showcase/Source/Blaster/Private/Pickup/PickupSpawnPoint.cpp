// Fill out your copyright notice in the Description page of Project Settings.


#include "Pickup/PickupSpawnPoint.h"

#include "Pickup/PickupActor.h"


// Sets default values
APickupSpawnPoint::APickupSpawnPoint()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
}

void APickupSpawnPoint::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		StartSpawnPickupTimer(nullptr);
	}
}

void APickupSpawnPoint::SpawnPickup()
{
	if (HasAuthority())
	{
		const int32 PickupNum = PickupClasses.Num();
		if (PickupNum > 0)
		{
			const int32 Selection = FMath::RandRange(0, PickupNum - 1);
			APickupActor* PickupActor = GetWorld()->SpawnActor<APickupActor>(
				PickupClasses[Selection], GetActorTransform());
			if (IsValid(PickupActor))
			{
				PickupActor->OnDestroyed.AddDynamic(this, &APickupSpawnPoint::StartSpawnPickupTimer);
			}
		}
	}
}

void APickupSpawnPoint::StartSpawnPickupTimer(AActor* DestroyActor)
{
	const float SpawnTime = FMath::RandRange(SpawnPickupTimeMin, SpawnPickupTimeMax);
	GetWorldTimerManager().SetTimer(SpawnPickupTimerHandle, this, &APickupSpawnPoint::SpawnPickup, SpawnTime);
}
