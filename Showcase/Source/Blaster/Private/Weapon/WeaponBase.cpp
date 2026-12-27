// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon/WeaponBase.h"

#include "ActorComponent/CombatComponent.h"
#include "Character/BlasterCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Net/UnrealNetwork.h"
#include "PlayerController/BlasterPlayerController.h"
#include "Sound/SoundCue.h"
#include "Weapon/Casting.h"


// Sets default values
AWeaponBase::AWeaponBase()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// SetReplicatingMovement(true);
	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMesh"));
	SetRootComponent(WeaponMesh);
	WeaponMesh->SetCollisionResponseToAllChannels(ECR_Block);
	WeaponMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetCollisionObjectType(ECC_Weapon);

	DepthStencilVal = CUSTOM_DEPTH_BLUE;
	WeaponMesh->CustomDepthStencilValue = DepthStencilVal;
	WeaponMesh->MarkRenderStateDirty();
	SetEnabledCustomDepth(true);

	AreaSphere = CreateDefaultSubobject<USphereComponent>(TEXT("AreaSphere"));
	AreaSphere->SetupAttachment(RootComponent);
	AreaSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	AreaSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AreaSphere->SetCollisionObjectType(ECC_Weapon);
	WeaponState = EWeaponState::EWS_Initial;

	PickupWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("PickupWidget"));
	PickupWidget->SetupAttachment(RootComponent);

	FiringRate = 1.f;
	GetWeaponMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	bAutomatic = false;
	ReloadSectionName = FName("Rifle");
	bIsEquippedPhysical = false;
}


void AWeaponBase::Fire(const FVector HitTargetPoint)
{
	if (IsValid(WeaponMesh) && IsValid(FireAnimation))
	{
		WeaponMesh->PlayAnimation(FireAnimation, false);
	}
	if (IsValid(CastingClass) && IsValid(GetWeaponMesh()))
	{
		if (const USkeletalMeshSocket* AmmoEjectSocket = GetWeaponMesh()->GetSocketByName("AmmoEject"))
		{
			const FTransform AmmoSocketTransform = AmmoEjectSocket->GetSocketTransform(GetWeaponMesh());

			if (UWorld* World = GetWorld())
			{
				FActorSpawnParameters SpawnParameters;
				SpawnParameters.Owner = GetOwner();
				World->SpawnActor<ACasting>(CastingClass, AmmoSocketTransform.GetLocation(),
				                            AmmoSocketTransform.GetRotation().Rotator());
			}
		}
	}
}

void AWeaponBase::Dropped()
{
	FDetachmentTransformRules DetachRules(EDetachmentRule::KeepWorld, false);
	if (USceneComponent* Root = GetRootComponent())
	{
		Root->DetachFromComponent(DetachRules);
	}
	SetEquipState(EWeaponState::EWS_Dropped);
	SetOwner(nullptr);
	BlasterPlayerController = nullptr;
	BlasterCharacter = nullptr;
}


// Called when the game starts or when spawned
void AWeaponBase::BeginPlay()
{
	Super::BeginPlay();
	ShowPickupWidget(false);
	ForecastAmount = AmmoAmount;


	AreaSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AreaSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	if (HasAuthority())
	{
		AreaSphere->OnComponentBeginOverlap.AddDynamic(this, &AWeaponBase::OnAreaSphereBeginOverlap);
		AreaSphere->OnComponentEndOverlap.AddDynamic(this, &AWeaponBase::OnAreaSphereEndOverlap);
	}
}

void AWeaponBase::OnAreaSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                           UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
                                           const FHitResult& SweepResult)
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(OtherActor);
	if (!IsValid(Character))return;
	if (Character->GetIsHoldingFlag()) return;
	if (WeaponType == EWeaponType::EWT_Flag && Character->GetTeamType() == TeamType) return;
	Character->SetOverlappingWeapon(this);
}

void AWeaponBase::OnAreaSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                         UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(OtherActor);
	if (!IsValid(Character))return;
	if (IsValid(PickupWidget))
	{
		Character->SetOverlappingWeapon(nullptr);
	}
}

UMeshComponent* AWeaponBase::GetShowMesh() const
{
	return WeaponMesh;
}

void AWeaponBase::ShowPickupWidget(bool bIsShow)
{
	if (IsValid(PickupWidget))
	{
		PickupWidget->SetVisibility(bIsShow);
	}
}

void AWeaponBase::SetEquipState(EWeaponState InState)
{
	WeaponState = InState;
	UpdateWeaponState();
}

void AWeaponBase::OnRep_AmmoAmount(int32 LastAmmoAmount)
{
	ForecastAmount = AmmoAmount;
	SetHUDWeaponAmmo();
	if (WeaponType == EWeaponType::EWT_Shotgun && IsFull())
	{
		if (IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetCombatComponent()))
		{
			GetBlasterCharacter()->GetCombatComponent()->JumpShotgunReloadEnd();
		}
	}
}

void AWeaponBase::Client_ReceiveAuthAmmo_Implementation(int32 InAmmoAmount)
{
	AmmoAmount = InAmmoAmount;
	ForecastAmount = AmmoAmount;

	Sequence--;
	if (Sequence > 0)
	{
		ForecastAmount -= Sequence;
	}
	AmmoAmount = FMath::Max(0, AmmoAmount);
	SetHUDWeaponAmmo();
}

void AWeaponBase::SpendAmmo()
{
	if (!HasAuthority()) return;

	AmmoAmount = FMath::Clamp(AmmoAmount - 1, 0, MagCapacity);
	Client_ReceiveAuthAmmo(AmmoAmount);
	// SetHUDWeaponAmmo();
}


void AWeaponBase::SetHUDWeaponAmmo()
{
	if (IsValid(GetBlasterPlayerController()))
	{
		GetBlasterPlayerController()->SetHUDWeaponAmmo(ForecastAmount);
	}
}

void AWeaponBase::OnRep_WeaponState()
{
	UpdateWeaponState();
}

void AWeaponBase::UpdateWeaponState()
{
	switch (WeaponState)
	{
	case EWeaponState::EWS_Equipped:
		OnEquippedWeaponState();
		break;
	case EWeaponState::EWS_EquippedSecondary:
		OnEquippedWeaponState();
		break;
	case EWeaponState::EWS_Dropped:
		OnDropWeaponState();
		break;
	default:
		if (HasAuthority())
		{
			AreaSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			AreaSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		}
		WeaponMesh->SetSimulatePhysics(false);
		WeaponMesh->SetEnableGravity(false);
		WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		break;
	}
}

void AWeaponBase::OnEquippedWeaponState()
{
	GetAreaSphere()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShowPickupWidget(false);
	GetShowMesh()->SetSimulatePhysics(false);
	GetShowMesh()->SetEnableGravity(false);
	GetShowMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (bIsEquippedPhysical)
	{
		GetShowMesh()->SetEnableGravity(true);
		GetShowMesh()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetShowMesh()->SetCollisionResponseToAllChannels(ECR_Ignore);
	}
	SetEnabledCustomDepth(false);
}

void AWeaponBase::OnDropWeaponState()
{
	if (HasAuthority())
	{
		GetAreaSphere()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	GetShowMesh()->SetSimulatePhysics(true);
	GetShowMesh()->SetEnableGravity(true);
	GetShowMesh()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetShowMesh()->SetCollisionResponseToAllChannels(ECR_Block);
	GetShowMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetShowMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetShowMesh()->AddImpulse(GetActorForwardVector() * 200.f + GetActorUpVector() * 100.f, NAME_None, true);
	SetEnabledCustomDepth(true);
}

void AWeaponBase::OnDroppedMeshSleep(UPrimitiveComponent* SleepingComponent, FName BoneName)
{
	// SetEquipState(EWeaponState::EWS_Dropped);
	ForceNetUpdate();
	WeaponMesh->OnComponentSleep.RemoveDynamic(this, &AWeaponBase::OnDroppedMeshSleep);
}

void AWeaponBase::PlayEquippedSound() const
{
	if (IsValid(EquippedSound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, EquippedSound, GetActorLocation());
	}
}

void AWeaponBase::PlayEmptySound() const
{
	if (IsValid(EmptySound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, EmptySound, GetActorLocation());
	}
}

void AWeaponBase::PlayReloadAnimMontage() const
{
	// if (IsValid(ReloadAnimation) && IsValid(WeaponMesh))
	// {
	// 	WeaponMesh->PlayAnimation(ReloadAnimation, false);
	// }
}

void AWeaponBase::PlayReloadSound() const
{
	if (IsValid(ReloadSound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, ReloadSound, GetActorLocation());
	}
}

bool AWeaponBase::ShouldUseScatter()
{
	return bUseScatter || (bIsAimingUseScatter && IsValid(GetBlasterCharacter()) &&
		!GetBlasterCharacter()->IsAiming());
}


void AWeaponBase::PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint,
                                   const FVector_NetQuantizeNormal& ImpactNormal) const
{
}

ABlasterCharacter* AWeaponBase::GetWeaponOwner() const
{
	return Cast<ABlasterCharacter>(GetOwner());
}

ABlasterPlayerController* AWeaponBase::GetWeaponOwnerController() const
{
	if (IsValid(GetWeaponOwner()))
	{
		return Cast<ABlasterPlayerController>(GetWeaponOwner()->GetController());
	}
	return nullptr;
}

void AWeaponBase::SetEnabledCustomDepth(bool bEnabled) const
{
	if (IsValid(WeaponMesh))
	{
		WeaponMesh->SetRenderCustomDepth(bEnabled);
	}
}


ABlasterCharacter* AWeaponBase::GetBlasterCharacter()
{
	if (!IsValid(BlasterCharacter))
	{
		BlasterCharacter = Cast<ABlasterCharacter>(GetOwner());
	}
	return BlasterCharacter;
}

ABlasterPlayerController* AWeaponBase::GetBlasterPlayerController()
{
	if (!IsValid(BlasterPlayerController))
	{
		if (IsValid(GetBlasterCharacter()))
		{
			BlasterPlayerController = Cast<ABlasterPlayerController>(GetBlasterCharacter()->GetController());
		}
	}
	return BlasterPlayerController;
}


// Called every frame
void AWeaponBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsValid(WeaponMesh) && WeaponState == EWeaponState::EWS_Initial)
	{
		WeaponMesh->AddWorldRotation(FRotator(0.f, BaseRotator * DeltaTime, 0.f));
	}
}

void AWeaponBase::OnRep_Owner()
{
	if (Owner == nullptr)
	{
		BlasterCharacter = nullptr;
		BlasterPlayerController = nullptr;
	}
	else
	{
		if (IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetEquippedWeapon()) &&
			GetBlasterCharacter()->GetEquippedWeapon() == this)
		{
			SetHUDWeaponAmmo();
		}
	}
}

bool AWeaponBase::IsEmpty() const
{
	return AmmoAmount <= 0;
}

bool AWeaponBase::IsLocalEmpty() const
{
	if (IsValid(GetOwner()) && GetOwner()->HasAuthority())
	{
		return IsEmpty();
	}
	return ForecastAmount <= 0;
}

bool AWeaponBase::IsFull() const
{
	return AmmoAmount == MagCapacity;
}

bool AWeaponBase::IsLocalFull() const
{
	if (IsValid(GetOwner()) && GetOwner()->HasAuthority())
	{
		return IsFull();
	}
	return ForecastAmount == MagCapacity;
}

void AWeaponBase::AddAmount(int32 Amount)
{
	AmmoAmount += Amount;
}

void AWeaponBase::Destroyed()
{
	SetOwner(nullptr);
	BlasterPlayerController = nullptr;
	BlasterCharacter = nullptr;
	Super::Destroyed();
}

void AWeaponBase::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWeaponBase, WeaponState);
	DOREPLIFETIME(AWeaponBase, AmmoAmount);
}

void AWeaponBase::Multicast_ShotFX_Implementation(const FVector_NetQuantize& ImpactPoint,
                                                  const FVector_NetQuantizeNormal& ImpactNormal) const
{
	PlayImpactShotFX(ImpactPoint, ImpactNormal);
}

FVector AWeaponBase::TraceEndWithScatter(const FVector& HitTarget) const
{
	FVector TraceStart = FVector();
	if (IsValid(GetWeaponMesh()))
	{
		if (const USkeletalMeshSocket* MuzzleSocket = GetWeaponMesh()->GetSocketByName("MuzzleFlash"))
		{
			TraceStart = MuzzleSocket->GetSocketLocation(GetWeaponMesh());
		}
	}
	FVector ToTargetNormalize = (HitTarget - TraceStart).GetSafeNormal();
	FVector SphereCenter = TraceStart + ToTargetNormalize * DistanceToSphere;
	FVector RandVec = UKismetMathLibrary::RandomUnitVector() * FMath::FRandRange(0.f, SphereRadius);
	FVector EndVec = SphereCenter + RandVec;
	FVector TraceEnd = TraceStart + (EndVec - TraceStart).GetSafeNormal() * TRACE_LENGTH;
	return TraceEnd;
}

FVector AWeaponBase::GetMuzzleSocketLocation() const
{
	if (IsValid(GetWeaponMesh()))
	{
		if (const USkeletalMeshSocket* MuzzleSocket = GetWeaponMesh()->GetSocketByName(FName("MuzzleFlash")))
		{
			return MuzzleSocket->GetSocketLocation(GetWeaponMesh());
		}
	}
	return FVector::ZeroVector;
}
