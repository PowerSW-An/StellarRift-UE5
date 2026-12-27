// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weapon/WeaponBase.h"
#include "ProjectileWeaponBase.generated.h"
class AProjectileActor;
/**
 * 
 */
UCLASS()
class BLASTER_API AProjectileWeaponBase : public AWeaponBase
{
	GENERATED_BODY()
	AProjectileWeaponBase();
protected:
	UPROPERTY(EditAnywhere)
	TSubclassOf<AProjectileActor> ProjectileClass;
	
	UPROPERTY(EditAnywhere)
	TSubclassOf<AProjectileActor> ServerSideRewindProjectileClass;
	
	virtual void PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint, const FVector_NetQuantizeNormal& ImpactNormal) const override;

	
public:
	virtual void Fire(const FVector HitTargetPoint) override;
	
	
	
};
