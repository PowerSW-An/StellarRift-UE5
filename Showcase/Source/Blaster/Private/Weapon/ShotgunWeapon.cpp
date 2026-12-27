// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/ShotgunWeapon.h"

#include "Character/BlasterCharacter.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Particles/ParticleSystem.h"
#include "PlayerController/BlasterPlayerController.h"
#include "Sound/SoundCue.h"


AShotgunWeapon::AShotgunWeapon()
{
	NumberOfPellets = 15;

	WeaponType = EWeaponType::EWT_Shotgun;
	FireType = EFireType::EFT_Shotgun;
}

void AShotgunWeapon::Fire(const FVector HitTargetPoint)
{
	AWeaponBase::Fire(HitTargetPoint);
}

void AShotgunWeapon::ShotgunFire(const FVector& AuthMuzzleLocation, const TArray<FVector_NetQuantize>& HitTargetPoints)
{
	AWeaponBase::Fire(FVector());

	if (!IsValid(GetWeaponMesh())) return;
	const USkeletalMeshSocket* MuzzleSocket = GetWeaponMesh()->GetSocketByName(FName("MuzzleFlash"));
	if (!MuzzleSocket) return;

	// 服务器一律用客户端上报的枪口: 与 ShotgunTraceEndWithScatter 的锥心同源
	const FVector TraceStart = HasAuthority()
		? AuthMuzzleLocation
		: MuzzleSocket->GetSocketTransform(GetWeaponMesh()).GetLocation();

	for (const FVector& HitPoint : HitTargetPoints)
	{
		FHitResult HitResult;
		WeaponTraceHit(TraceStart, HitPoint, HitResult);   // 只为 impact / beam FX
	}
	PlayMuzzleEffect();
}



void AShotgunWeapon::ShotgunTraceEndWithScatter(const FVector& MuzzleLocation, const FVector& HitTargetPoint,
                                                int32 InSeed, TArray<FVector_NetQuantize>& OutEndPoints) const
{
	const FVector TraceStart = MuzzleLocation;
	const FVector ToTargetDirection = (HitTargetPoint - TraceStart).GetSafeNormal();
	const FVector SphereCenter = TraceStart + ToTargetDirection * DistanceToSphere;

	FRandomStream Stream(InSeed);
	OutEndPoints.Reset(NumberOfPellets);
	for (int32 i = 0; i < NumberOfPellets; i++)
	{
		const FVector RandDir = Stream.VRand();
		const float RandLen = Stream.FRandRange(0.f, SphereRadius);
		const FVector EndVec = SphereCenter + RandDir * RandLen;
		OutEndPoints.Emplace(TraceStart + (EndVec - TraceStart).GetSafeNormal() * TRACE_LENGTH);
		// FColor LineColor = FColor::Blue;
		// if (HasAuthority())
		// {
		// 	LineColor = FColor::Red;
		// }
		// DrawDebugLine(GetWorld(), TraceStart, TraceStart + (EndVec - TraceStart).GetSafeNormal() * TRACE_LENGTH, LineColor,true);
	}
}

void AShotgunWeapon::PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint,
                                      const FVector_NetQuantizeNormal& ImpactNormal) const
{
	if (IsValid(ImpactParticle))
		UGameplayStatics::SpawnEmitterAtLocation(this, ImpactParticle, ImpactPoint, ImpactNormal.Rotation());
	if (IsValid(ImpactSoundCue))
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSoundCue, ImpactPoint, .5f, FMath::FRandRange(-.5f, .5f));
}

void AShotgunWeapon::ResolveDamageByCurrentFrame(const FVector& MuzzleLocation,
												 const TArray<FVector_NetQuantize>& HitTargetPoints)
{
	if (!HasAuthority()) return;

	ABlasterCharacter* Shooter = GetBlasterCharacter();
	AController* ShooterController = GetWeaponOwnerController();
	UWorld* World = GetWorld();
	if (!IsValid(Shooter) || !IsValid(ShooterController) || !IsValid(World)) return;

	TMap<ABlasterCharacter*, float> HitDamageMap;
	for (const FVector& HitPoint : HitTargetPoints)
	{
		FHitResult HitResult;
		// 纯判定 trace, 不播 FX(避免服务器重复 spawn 粒子)
		if (!World->LineTraceSingleByChannel(HitResult, MuzzleLocation, HitPoint, ECC_Visibility)) continue;

		ABlasterCharacter* HitCharacter = Cast<ABlasterCharacter>(HitResult.GetActor());
		if (!IsValid(HitCharacter) || HitCharacter == Shooter) continue;
		const float CurrentDamage = HitResult.BoneName == FName("head") ? HeadDamage : Damage;
		HitDamageMap.FindOrAdd(HitCharacter) += CurrentDamage;   
	}

	for (const TPair<ABlasterCharacter*, float>& Pair : HitDamageMap)
	{
		if (Pair.Value > 0.f)
		{
			UGameplayStatics::ApplyDamage(Pair.Key, Pair.Value, ShooterController, Shooter,
										  UDamageType::StaticClass());
		}
	}
}
