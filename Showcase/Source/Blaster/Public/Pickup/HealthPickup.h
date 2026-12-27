// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Pickup/PickupActor.h"
#include "HealthPickup.generated.h"

/**
 * 
 */
UCLASS()
class BLASTER_API AHealthPickup : public APickupActor
{
	GENERATED_BODY()

public:
	AHealthPickup();
	virtual void Destroyed() override;
	
protected:
	virtual void OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult) override;
	
private:
	UPROPERTY(EditDefaultsOnly)
	float HealthAmount;
	
	UPROPERTY(EditDefaultsOnly)
	float HealthTime;
	
	
};
