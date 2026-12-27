// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/ProjectileWeaponBase.h"

#include "Engine/SkeletalMeshSocket.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundCue.h"
#include "Weapon/ProjectileActor.h"
#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"
static TAutoConsoleVariable<int32> CVarDemoHostProjectileRewind(
	TEXT("sr.DemoHostProjectileRewind"), 0,
	TEXT("Capture-only: let the locally controlled host use the server-side rewind projectile."), ECVF_Cheat);
#endif

AProjectileWeaponBase::AProjectileWeaponBase()
{
	FireType = EFireType::EFT_Projectile;
}

void AProjectileWeaponBase::PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint,
                                             const FVector_NetQuantizeNormal& ImpactNormal) const
{
	const AProjectileActor* ProjectileClassDefault = GetDefault<AProjectileActor>(ProjectileClass);
	if (IsValid(ProjectileClassDefault->ImpactParticle))
		UGameplayStatics::SpawnEmitterAtLocation(this, ProjectileClassDefault->ImpactParticle, ImpactPoint,
		                                         ImpactNormal.Rotation());
	if (IsValid(ProjectileClassDefault->ImpactSoundCue))
		UGameplayStatics::PlaySoundAtLocation(this, ProjectileClassDefault->ImpactSoundCue, ImpactPoint);
}

void AProjectileWeaponBase::Fire(const FVector HitTargetPoint)
{
	Super::Fire(HitTargetPoint);
	APawn* InstigatorPawn = Cast<APawn>(GetOwner());
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = GetOwner();
	SpawnParameters.Instigator = InstigatorPawn;
	if (IsValid(ProjectileClass) && IsValid(GetWeaponMesh()))
	{
		const USkeletalMeshSocket* MuzzleSocket = GetWeaponMesh()->GetSocketByName(FName("MuzzleFlash"));
		UWorld* World = GetWorld();

		if (IsValid(MuzzleSocket) && IsValid(World))
		{
			const FTransform MuzzleSocketTransform = MuzzleSocket->GetSocketTransform(GetWeaponMesh());
			const FRotator MuzzleRotation = (HitTargetPoint - MuzzleSocketTransform.GetLocation()).Rotation();
			AProjectileActor* SpawnProjectileActor;
			if (bUseServerRewind)
			{
				if (InstigatorPawn->HasAuthority())
				{
					bool bDemoRewind = false;
#if !UE_BUILD_SHIPPING
					bDemoRewind = CVarDemoHostProjectileRewind.GetValueOnGameThread() != 0;
#endif
					if (InstigatorPawn->IsLocallyControlled() && !bDemoRewind)
					{
						SpawnProjectileActor = World->SpawnActor<AProjectileActor>(
							ProjectileClass, MuzzleSocketTransform.GetLocation(),
							MuzzleRotation, SpawnParameters);
						SpawnProjectileActor->bUseServerSideRewind = false;
					}
					else
					{
						SpawnProjectileActor = World->SpawnActor<AProjectileActor>(ServerSideRewindProjectileClass,MuzzleSocketTransform.GetLocation(),
							MuzzleRotation, SpawnParameters);
						SpawnProjectileActor->bUseServerSideRewind = true;
						UE_LOG(LogTemp, Display, TEXT("SRPROJ Fire rewind class=%s authority=1 local=1"), *GetNameSafe(ServerSideRewindProjectileClass));
					}
				}
				else
				{
					if (InstigatorPawn->IsLocallyControlled())
					{
						SpawnProjectileActor = World->SpawnActor<AProjectileActor>(
							ServerSideRewindProjectileClass, MuzzleSocketTransform.GetLocation(),
							MuzzleRotation, SpawnParameters);
						SpawnProjectileActor->bUseServerSideRewind = false;
						SpawnProjectileActor->TraceStart = MuzzleSocketTransform.GetLocation();
						SpawnProjectileActor->InitialVelocity = SpawnProjectileActor->GetActorForwardVector() *
							SpawnProjectileActor->InitialSpeed;
					}
					else
					{
						SpawnProjectileActor = World->SpawnActor<AProjectileActor>(
							ServerSideRewindProjectileClass, MuzzleSocketTransform.GetLocation(),
							MuzzleRotation, SpawnParameters);
						SpawnProjectileActor->bUseServerSideRewind = false;
					}
				}
			}
			else
			{
				if (InstigatorPawn->HasAuthority())
				{
					SpawnProjectileActor = World->SpawnActor<AProjectileActor>(
						ProjectileClass, MuzzleSocketTransform.GetLocation(),
						MuzzleRotation, SpawnParameters);
					SpawnProjectileActor->bUseServerSideRewind = false;
				}
			}
		}
	}
}
