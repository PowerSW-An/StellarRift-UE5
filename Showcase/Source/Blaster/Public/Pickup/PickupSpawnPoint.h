// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PickupSpawnPoint.generated.h"

class APickupActor;

UCLASS()
class BLASTER_API APickupSpawnPoint : public AActor
{
	GENERATED_BODY()

public:
	APickupSpawnPoint();
	virtual void BeginPlay() override;

protected:
	UPROPERTY(EditAnywhere)
	TArray<TSubclassOf<APickupActor>> PickupClasses;
	
	UPROPERTY(EditAnywhere)
	float SpawnPickupTimeMin;
	
	UPROPERTY(EditAnywhere)
	float SpawnPickupTimeMax;
	
private:
	FTimerHandle SpawnPickupTimerHandle;
	
	void SpawnPickup();
	
	UFUNCTION()
	void StartSpawnPickupTimer(AActor* DestroyActor);

	
};
