// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/ProjectileActor.h"

#include "Character/BlasterCharacter.h"
#include "Components/BoxComponent.h"
// #include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemInstance.h"
#include "ActorComponent/LagCompensationComponent.h"
#include "ActorComponent/RocketMovementComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Weapon/ProjectileWeaponBase.h"
#include "Engine/Engine.h"
#include "FunctionLibrary/CombatFunctionLibrary.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "PlayerController/BlasterPlayerController.h"
#include "Sound/SoundCue.h"
#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"
static TAutoConsoleVariable<int32> CVarDemoProjectileSpeed(
	TEXT("sr.DemoProjectileSpeed"), 0,
	TEXT("Capture-only slow motion for ServerSideRewind projectiles (cm/s). 0 = blueprint speed."), ECVF_Cheat);
#endif

// Sets default values
AProjectileActor::AProjectileActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	DamageInnerRadius = 300.f;
	DamageOuterRadius = 500.f;

	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionComp"));
	SetRootComponent(CollisionBox);
	CollisionBox->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionBox->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CollisionBox->SetCollisionResponseToChannel(ECC_SkeletalMesh, ECR_Block);

	CollisionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);


	// ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	// ProjectileMovement->bRotationFollowsVelocity = true;
}


void AProjectileActor::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	// Capture-only slow motion for the ballistic rewind showcase. 0 = use the blueprint speed.
	if (GetClass()->GetName().Contains(TEXT("ServerSideRewind")))
	{
		const int32 DemoSpeed = CVarDemoProjectileSpeed.GetValueOnGameThread();
		if (DemoSpeed > 0)
		{
			if (UProjectileMovementComponent* PM = FindComponentByClass<UProjectileMovementComponent>())
			{
				PM->InitialSpeed = DemoSpeed;
				PM->MaxSpeed = DemoSpeed;
			}
		}
	}
#endif
	if (IsValid(Trace))
	{
		TraceComponent = UGameplayStatics::SpawnEmitterAttached(
			Trace,
			CollisionBox,
			FName(),
			GetActorLocation(),
			GetActorRotation(),
			FVector(1),
			EAttachLocation::KeepWorldPosition
		);
	}

	if (IsValid(TrailSystem))
	{
		TrailSystemComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
			TrailSystem,
			GetRootComponent(),
			FName(),
			GetActorLocation(),
			GetActorRotation(),
			EAttachLocation::KeepWorldPosition,
			false
		);
	}

	// 忽略持有者（开枪的人）：把 Owner / Instigator 加进扫掠移动的忽略列表，
	// 这样 ProjectileMovement 的 SafeMoveUpdatedComponent 扫掠时根本不会和持有者的组件产生 Hit。
	// 注意：这是 UPrimitiveComponent::MoveIgnoreActors，只对“扫掠移动”生效，正好符合本项目。
	if (AActor* OwnerActor = GetOwner())
	{
		CollisionBox->IgnoreActorWhenMoving(OwnerActor, true);
	}
	if (APawn* InstigatorPawn = GetInstigator())
	{
		CollisionBox->IgnoreActorWhenMoving(InstigatorPawn, true);
	}

	if (HasAuthority())
	{
		CollisionBox->OnComponentHit.AddDynamic(this, &AProjectileActor::OnProjectileHit);
	}


	if (HasAuthority())
	{
		const UWorld* World = GetWorld();
		FirServerTime = World ? World->GetTimeSeconds() : 0.f;
		FireOrigin = GetActorLocation();

		FireVelocity = GetVelocity();
		if (FireVelocity.IsNearlyZero() && IsValid(ProjectileMovement))
		{
			FireVelocity = GetActorForwardVector() * ProjectileMovement->InitialSpeed;
		}

		TrailLocations.Reset();
		TrailTimes.Reset();
		TrailLocations.Add(FireOrigin);
		TrailTimes.Add(FirServerTime);
	}
}


void AProjectileActor::OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
                                       UPrimitiveComponent* OtherComp,
                                       FVector NormalImpulse, const FHitResult& Hit)
{
	if (OtherActor == this || OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return;
	}
	Multicast_ShotFX();
}

void AProjectileActor::PlayShotFX() const
{
	if (IsValid(ImpactParticle))
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), ImpactParticle, GetActorTransform());
	if (IsValid(ImpactSoundCue))
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSoundCue, GetActorLocation());
}

void AProjectileActor::Multicast_ShotFX_Implementation()
{
	PlayShotFX();
	Destroy();
}

void AProjectileActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || bRewindResolved) return;

	const UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	const float NowTime = World->GetTimeSeconds();
	if (TrailTimes.Num() > 0 && NowTime - TrailTimes.Last() < TrailMinInterval)
	{
		//同帧去重
		return;
	}

	TrailTimes.Add(NowTime);
	TrailLocations.Add(GetActorLocation());

	if (TrailTimes.Num() > TrailMaxPoints)
	{
		const int32 Overflow = TrailTimes.Num() - TrailMaxPoints;
		TrailTimes.RemoveAt(0, Overflow);
		TrailLocations.RemoveAt(0, Overflow);
	}
}

void AProjectileActor::Destroyed()
{
	Super::Destroyed();
}

void AProjectileActor::StartDestroyTimer()
{
	GetWorldTimerManager().SetTimer(DestroyTimer, this, &AProjectileActor::DestroyTimerFinished, DestroyTime);
}

void AProjectileActor::DestroyTimerFinished()
{
	Destroy();
}

void AProjectileActor::ExplodeDamage()
{
	APawn* Pawn = Cast<APawn>(GetInstigator());
	if (!IsValid(Pawn)) return;;
	AController* Controller = Pawn->GetController();
	if (!IsValid(Controller)) return;
	if (!HasAuthority()) return;

	TArray<AActor*> IgnoreActors;
	// IgnoreActors.Add(Pawn);
	const bool bHit = UGameplayStatics::ApplyRadialDamageWithFalloff(
		this, Damage, MinDamage, GetActorLocation(),
		DamageInnerRadius, DamageOuterRadius, 1.f,
		UDamageType::StaticClass(), IgnoreActors, this, Controller);
}

void AProjectileActor::ShowDebugPredictProjectPath()
{
	FPredictProjectilePathParams PathParams;
	PathParams.bTraceComplex = false;
	PathParams.bTraceWithChannel = true;
	PathParams.bTraceWithCollision = true;
	PathParams.DrawDebugTime = 5.f;
	PathParams.DrawDebugType = EDrawDebugTrace::ForDuration;
	if (IsValid(ProjectileMovement))
	{
		PathParams.LaunchVelocity = GetActorForwardVector() * ProjectileMovement->InitialSpeed;
		PathParams.OverrideGravityZ = ProjectileMovement->GetGravityZ();
	}
	else if (IsValid(RocketMovementComponent))
	{
		PathParams.LaunchVelocity = GetActorForwardVector() * RocketMovementComponent->InitialSpeed;
		PathParams.OverrideGravityZ = RocketMovementComponent->GetGravityZ();
	}
	PathParams.MaxSimTime = 4.f;
	PathParams.ProjectileRadius = 5.f;
	//每秒模拟30次
	PathParams.SimFrequency = 30.f;
	PathParams.StartLocation = GetActorLocation();
	PathParams.TraceChannel = ECC_Visibility;
	PathParams.ActorsToIgnore.Add(this);

	FPredictProjectilePathResult PathResult;

	UGameplayStatics::PredictProjectilePath(this, PathParams, PathResult);
}

void AProjectileActor::ApplyDamageHit(AActor* OtherActor,bool bIsHead) const
{
	if (IsValid(OtherActor) && OtherActor->Implements<UInteractWithCrosshairsInterface>())
	{
		const float CurrentDamage = bIsHead ? HeadDamage : Damage;
		ACharacter* OwnerCharacter = Cast<ACharacter>(GetInstigator());
		if (IsValid(OwnerCharacter))
		{
			if (Damage > 0)
			{
				UGameplayStatics::ApplyDamage(OtherActor, CurrentDamage, OwnerCharacter->GetController(), OwnerCharacter,
				                              UDamageType::StaticClass());
			}
		}
	}
}

void AProjectileActor::AppendTrailPoint()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float NowTime = World->GetTimeSeconds();
	const FVector Location = GetActorLocation();
	if (TrailTimes.Num() > 0 && TrailTimes.Last() > NowTime)
	{
		return;
	}
	// if (TrailTimes.Num() > 0 && FMath::IsNearlyEqual(TrailTimes.Last(), NowTime) && FVector::DistSquared(
	// 	TrailLocations.Last(), Location) < 1.f)
	// {
	// 	return;
	// }
	TrailTimes.Add(NowTime);
	TrailLocations.Add(Location);
	if (TrailTimes.Num() > TrailMaxPoints)
	{
		const int32 Overflow = TrailTimes.Num() - TrailMaxPoints;
		TrailTimes.RemoveAt(0, Overflow);
		TrailLocations.RemoveAt(0, Overflow);
	}
}

EProjectileRewindResult AProjectileActor::TryResolveByReplay()
{
	UE_LOG(LogTemp, Display, TEXT("SRPROJ TryResolve enter class=%s resolved=%d trail=%d damage=%.0f"),
		*GetClass()->GetName(), int32(bRewindResolved), TrailTimes.Num(), Damage);
	if (bRewindResolved)
	{
		return EProjectileRewindResult::EPRR_Null;
	}
	bRewindResolved = true;

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return EProjectileRewindResult::EPRR_Null;
	}
	if (Damage <= 0.f) return EProjectileRewindResult::EPRR_Null;

	ABlasterCharacter* Shooter = Cast<ABlasterCharacter>(GetInstigator());
	ULagCompensationComponent* LagComp = IsValid(Shooter) ? Shooter->GetLagCompensationComponent() : nullptr;
	if (!IsValid(LagComp)) return EProjectileRewindResult::EPRR_Null;

	AppendTrailPoint();

	if (TrailTimes.Num() < 2)
	{
		const FVector EndLocation = TrailLocations.Num() > 0 ? TrailLocations.Last() : GetActorLocation();

		TrailLocations.Reset();
		TrailTimes.Reset();
		TrailLocations.Add(FireOrigin);
		TrailTimes.Add(FirServerTime);

		TrailLocations.Add(EndLocation);
		TrailTimes.Add(FMath::Max(World->GetTimeSeconds(), FirServerTime));
	}

	if (TrailTimes.Num() < 2)
	{
		return EProjectileRewindResult::EPRR_Fast;
	}

	float OWTT = UCombatFunctionLibrary::GetOWTTTime(Shooter);

	const float Radius = IsValid(CollisionBox) ? CollisionBox->GetScaledBoxExtent().GetMax() + 3.f : 8.f;

	FServerSideRewindResult Result;
	const bool bHit = LagComp->ServerBallisticTrailCheck(TrailLocations, TrailTimes,
	                                                     OWTT, Radius, Shooter,
	                                                     Result);
	UE_LOG(LogTemp, Display, TEXT("SRPROJ TryResolve result hit=%d trail=%d owtt=%.3f radius=%.1f hitactor=%s hithead=%d"),
		int32(bHit), TrailTimes.Num(), OWTT, Radius, *GetNameSafe(Result.HitActor), int32(Result.HitHead));
	if (bHit && IsValid(Result.HitActor))
	{
		const float CurrentDamage = Result.HitHead ? HeadDamage : Damage;
		UGameplayStatics::ApplyDamage(Result.HitActor, CurrentDamage, Shooter->GetController(), Shooter,
		                              UDamageType::StaticClass());
		return EProjectileRewindResult::EPRR_Success;
	}
	return EProjectileRewindResult::EPRR_Null;
}

void AProjectileActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (IsValid(GetInstigatorController()))
		{
			if (ABlasterPlayerController* BlasterPlayerController = Cast<ABlasterPlayerController>(
				GetInstigatorController()))
			{
				if (bUseServerSideRewind && !BlasterPlayerController->CheckIsHighPing())
				{
					TryResolveByReplay();
				}
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}


void AProjectileActor::Multicast_RemoveFXAndSound_Implementation() const
{
	PlayShotFX();
	if (IsValid(ProjectileMesh))
	{
		ProjectileMesh->SetVisibility(false);
	}
	if (IsValid(CollisionBox))
	{
		CollisionBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (IsValid(TrailSystemComponent) && TrailSystemComponent->GetSystemInstance())
	{
		TrailSystemComponent->Deactivate();
	}

	if (IsValid(ProjectileSoundComponent) && ProjectileSoundComponent->IsPlaying())
	{
		ProjectileSoundComponent->Stop();
	}
}
