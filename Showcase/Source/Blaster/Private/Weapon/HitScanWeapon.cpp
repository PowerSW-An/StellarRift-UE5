// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/HitScanWeapon.h"

#include "ActorComponent/CombatComponent.h"
#include "Character/BlasterCharacter.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "PlayerController/BlasterPlayerController.h"
#include "Sound/SoundCue.h"


AHitScanWeapon::AHitScanWeapon()
{
	Damage = 15.f;
	DistanceToSphere = 800.f;
	SphereRadius = 75.f;
	bUseScatter = false;
	HeadDamage = 30.f;
	FireType = EFireType::EFT_HitScan;
}

void AHitScanWeapon::Fire(const FVector HitTargetPoint)
{
	Super::Fire(HitTargetPoint);
	if (IsValid(GetWeaponMesh()))
	{
		if (const USkeletalMeshSocket* MuzzleSocket = GetWeaponMesh()->GetSocketByName(FName("MuzzleFlash")))
		{
			const FTransform MuzzleSocketTransform = MuzzleSocket->GetSocketTransform(GetWeaponMesh());
			if (MuzzleSocketTransform.IsValid())
			{
				const FVector StartPoint = MuzzleSocketTransform.GetLocation();
				FVector EndPoint = StartPoint + (HitTargetPoint - StartPoint) * 1.25f;
				ABlasterCharacter* OwerActor = GetWeaponOwner();
				ABlasterPlayerController* OwnerController = GetWeaponOwnerController();

				FHitResult HitResult;
				WeaponTraceHit(StartPoint, EndPoint, HitResult);
				if (IsValid(OwerActor) && IsValid(OwnerController))
				{
					const bool IsServerRewind = bUseServerRewind && !OwnerController->CheckIsHighPing();
					if (HasAuthority() && !IsServerRewind)
					{
						if (HitResult.GetActor() != OwerActor && HitResult.GetActor() && HitResult.GetActor()->
							Implements<
								UInteractWithCrosshairsInterface>())
						{
							float WeaponDamage = HitResult.BoneName == FName("head") ? HeadDamage : Damage;
							UGameplayStatics::ApplyDamage(HitResult.GetActor(), WeaponDamage, OwnerController,
							                              OwerActor,
							                              UDamageType::StaticClass());
						}
					}
					PlayMuzzleEffect();
					if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->IsLocallyControlled())
					{
						// if (HitResult.GetActor() != OwerActor && HitResult.GetActor() && HitResult.GetActor()->
						// 	Implements<
						// 		UInteractWithCrosshairsInterface>())
						// {
						// 	Cast<ABlasterCharacter>(HitResult.GetActor())->PlayHitReactAnimMontage();
						// }
					}
				}
			}
		}
	}
}

void AHitScanWeapon::PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint,
                                      const FVector_NetQuantizeNormal& ImpactNormal) const
{
	if (IsValid(ImpactParticle))
		UGameplayStatics::SpawnEmitterAtLocation(this, ImpactParticle, ImpactPoint, ImpactNormal.Rotation());
	if (IsValid(ImpactSoundCue))
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSoundCue, ImpactPoint);
}


void AHitScanWeapon::WeaponTraceHit(const FVector& TraceStart, const FVector& HitTarget,
                                    FHitResult& HitResult) const
{
	FVector BeamEnd = HitTarget;
	if (GetWorld()->LineTraceSingleByChannel(HitResult, TraceStart, HitTarget, ECC_Visibility))
	{
		if (HitResult.bBlockingHit)
		{
			BeamEnd = HitResult.ImpactPoint;
			PlayImpactShotFX(HitResult.ImpactPoint, HitResult.ImpactNormal);
		}
	}
	if (IsValid(BeamParticle))
	{
		UParticleSystemComponent* BeamParticleComponent = UGameplayStatics::SpawnEmitterAtLocation(
			GetWorld(), BeamParticle, TraceStart, FRotator::ZeroRotator);
		if (BeamParticleComponent)
		{
			BeamParticleComponent->SetVectorParameter(FName("Target"), BeamEnd);
		}
	}
}

void AHitScanWeapon::PlayMuzzleEffect() const
{
	if (IsValid(GetWeaponMesh()))
	{
		if (const USkeletalMeshSocket* MuzzleSocket = GetWeaponMesh()->GetSocketByName(FName("MuzzleFlash")))
		{
			const FTransform MuzzleSocketTransform = MuzzleSocket->GetSocketTransform(GetWeaponMesh());
			if (MuzzleSocketTransform.IsValid())
			{
				if (IsValid(FireMuzzleSound))
				{
					UGameplayStatics::PlaySoundAtLocation(this, FireMuzzleSound, MuzzleSocketTransform.GetLocation());
				}
				if (IsValid(FireMuzzleParticle))
				{
					UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), FireMuzzleParticle, MuzzleSocketTransform);
				}
			}
		}
	}
}

void AHitScanWeapon::MulticastPlayMuzzleEffect_Implementation() const
{
	if (IsValid(Cast<APawn>(GetOwner())) && !Cast<APawn>(GetOwner())->IsLocallyControlled())
	{
		PlayMuzzleEffect();
	}
}
