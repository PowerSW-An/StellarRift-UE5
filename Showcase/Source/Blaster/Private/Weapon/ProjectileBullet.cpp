// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/ProjectileBullet.h"

#include "Blaster/BlasterType.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "PlayerController/BlasterPlayerController.h"

AProjectileBullet::AProjectileBullet()
{
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->SetIsReplicated(true);
}

#if WITH_EDITOR
void AProjectileBullet::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	const FName PropertyName = PropertyChangedEvent.GetPropertyName();
	if (PropertyName == GET_MEMBER_NAME_CHECKED(AProjectileBullet, InitialSpeed))
	{
		if (IsValid(ProjectileMovement))
		{
			ProjectileMovement->InitialSpeed = InitialSpeed;
			ProjectileMovement->MaxSpeed = InitialSpeed;
		}
	}
}
#endif

void AProjectileBullet::BeginPlay()
{
	Super::BeginPlay();

	// ShowDebugPredictProjectPath();
}

void AProjectileBullet::OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                                        UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (HasAuthority())
	{
		const ABlasterPlayerController* OwnerPC = Cast<ABlasterPlayerController>(GetInstigatorController());
		const bool bIsServerRewind = bUseServerSideRewind && IsValid(OwnerPC) && !OwnerPC->CheckIsHighPing();
		UE_LOG(LogTemp, Display, TEXT("SRPROJ BulletHit class=%s other=%s useRewind=%d isRewind=%d ownerPC=%d loc=%s impact=%s"),
			*GetClass()->GetName(), *GetNameSafe(OtherActor), int32(bUseServerSideRewind), int32(bIsServerRewind), int32(IsValid(OwnerPC)),
			*GetActorLocation().ToString(), *Hit.ImpactPoint.ToString());
		if (bIsServerRewind)
		{
			const EProjectileRewindResult Type = TryResolveByReplay();
			FString EnStr = StaticEnum<EProjectileRewindResult>()->GetValueAsString(Type);
			if (Type == EProjectileRewindResult::EPRR_Fast)
			{
				ApplyDamageHit(OtherActor,Hit.BoneName == FName("head"));
			}
		}
		else
		{
			ApplyDamageHit(OtherActor,Hit.BoneName == FName("head"));
		}
	}
	Super::OnProjectileHit(HitComponent, OtherActor, OtherComp, NormalImpulse, Hit);
}
