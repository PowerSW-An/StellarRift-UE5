// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weapon/HitScanWeapon.h"
#include "ShotgunWeapon.generated.h"

/**
 * 
 */
UCLASS()
class BLASTER_API AShotgunWeapon : public AHitScanWeapon
{
	GENERATED_BODY()

public:
	AShotgunWeapon();
	virtual void Fire(const FVector HitTargetPoint) override;
	virtual  void ShotgunFire(const FVector& AuthMuzzleLocation,const TArray<FVector_NetQuantize>& HitTargetPoints);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shotgun")
	int32 NumberOfPellets;
	
	// void ShotgunTraceEndWithScatter(const FVector& HitTargetPoint, TArray<FVector_NetQuantize>& HitResults) const;
	
	void ShotgunTraceEndWithScatter(const FVector& MuzzleLocation, const FVector& HitTargetPoint,int32 InSeed, TArray<FVector_NetQuantize>& OutEndPoints) const;
	
	void ResolveDamageByCurrentFrame(const FVector& MuzzleLocation,const TArray<FVector_NetQuantize>& HitTargetPoints);
protected:
	virtual void PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint, const FVector_NetQuantizeNormal& ImpactNormal) const override;
};
