// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "WeaponBase.h"
#include "HitScanWeapon.generated.h"
class USoundCue;
UCLASS()
class BLASTER_API AHitScanWeapon : public AWeaponBase
{
	GENERATED_BODY()
	

public:
	AHitScanWeapon();
	virtual void Fire(const FVector HitTargetPoint) override;
	
protected:
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly, Category = "Fire")
	TObjectPtr<UParticleSystem> ImpactParticle;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly, Category = "Fire")
	TObjectPtr<USoundCue> ImpactSoundCue;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Fire")
	TObjectPtr<UParticleSystem> BeamParticle;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Fire")
	TObjectPtr<USoundBase> FireMuzzleSound;
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Fire")
	TObjectPtr<UParticleSystem> FireMuzzleParticle;
	
	
	
	
	virtual void PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint, const FVector_NetQuantizeNormal& ImpactNormal) const override;
	
	
protected:
	void WeaponTraceHit(const FVector& TraceStart, const FVector& HitTarget,FHitResult& HitResult) const;
	void PlayMuzzleEffect() const;
	UFUNCTION(NetMulticast,Unreliable)
	void MulticastPlayMuzzleEffect() const;
};
