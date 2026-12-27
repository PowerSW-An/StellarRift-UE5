// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BuffComponent.generated.h"


class ABlasterCharacter;

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class BLASTER_API UBuffComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	friend class ABlasterCharacter;
	UBuffComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void InitializeSpeed(float InBaseSpeed, float InCrouchSpeed);
	void InitializeJumpZVelocity(float InJumpZVelocity);
	
	void Heal(float HealthAmount, float HealthTime);
	void ReplenishShield(float ShieldAmount, float ShieldTime);
	void BuffSpeed(float InBaseSpeed, float InCrouchSpeed, float InSpeedTime);
	void BuffJump(float InJumpZVelocity, float InJumpTime);

protected:
	virtual void BeginPlay() override;
	
	UPROPERTY()
	TObjectPtr<ABlasterCharacter> BlasterCharacter;
	
private:
	void HealthRampup(float DeltaTime);
	void ReplenishShieldRampup(float DeltaTime);
	
	float AmountToHealth;
	float HealthRate;
	bool bIsHealing = false;
	
	float AmountToShield;
	float ShieldRate;
	float bIsReplenishShielding = false;
	
	float InitialBaseSpeed;
	float InitialCrouchSpeed;
	float InitialJumpZVelocity;
	
	FTimerHandle BuffSpeedTimerHandle;
	void ResetInitialBaseSpeed();
	
	FTimerHandle BuffJumpTimerHandle;
	void ResetInitialJumpZVelocity();
	
	UFUNCTION(NetMulticast,Reliable)
	void Multicast_SetMoveSpeed(float InBaseSpeed, float InCrouchSpeed);
	
	UFUNCTION(NetMulticast,Reliable)
	void Multicast_SetJumpZVelocity(float InJumpZVelocity);
};
