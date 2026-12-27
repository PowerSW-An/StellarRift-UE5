// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PickupActor.h"
#include "SpeedPickup.generated.h"

UCLASS()
class BLASTER_API ASpeedPickup : public APickupActor
{
	GENERATED_BODY()

public:

	ASpeedPickup();
	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
	virtual void OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult) override;
	
public:
	UPROPERTY(EditDefaultsOnly)
	float BuffBaseSpeed;
	
	UPROPERTY(EditDefaultsOnly)
	float BuffCrouchSpeed;
	
	UPROPERTY(EditDefaultsOnly)
	float BuffSpeedTime;
	
};
