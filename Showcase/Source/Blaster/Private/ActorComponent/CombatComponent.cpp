// Fill out your copyright notice in the Description page of Project Settings.


#include "ActorComponent/CombatComponent.h"

#include "ActorComponent/LagCompensationComponent.h"
#include "Camera/CameraComponent.h"
#include "Character/BlasterCharacter.h"
#include "Engine/SkeletalMeshSocket.h"
#include "FunctionLibrary/CombatFunctionLibrary.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "HUD/BlasterHUD.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "PlayerController/BlasterPlayerController.h"
#include "Weapon/ProjectileActor.h"
#include "Weapon/ShotgunWeapon.h"
#include "Weapon/WeaponBase.h"

// Sets default values for this component's properties
UCombatComponent::UCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	EquippedSpeedRate = 0.8f;
	AimingSpeedRate = 0.75f;
	ZoomedInterpSpeed = 20.f;
	bIsCanFire = true;

	// FOV 一定要有合法的初始值。BeginPlay 里 Pawn 可能还没有 Controller（服务器端就是），
	// 如果这里不初始化，DefaultZoomedFOV 会一直是 0，捡到武器后 ZoomedFOVInterp 会把相机 FOV 设成 0，
	// 引擎再把 FOV 夹到 0.001°，看起来就像"镜头怼到脸上/画面被拉到很近"。
	DefaultZoomedFOV = 90.f;
	CurrentZoomedFOV = DefaultZoomedFOV;
	StartARAmmoAmount = 30;
	StartRocketAmount = 10;
	StartPistolAmount = 15;
	StartSMGAmount = 35;
	StartShotgunAmount = 8;
	StartSniperRifleAmount = 10;
	StartGrenadeAmount = 5;
	CombatState = ECombatState::ECS_Unoccupied;

	MaxGrenades = 4;
	Grenades = MaxGrenades;
}

// Called when the game starts
void UCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	// 注意：这里不能用 IsLocallyControlled() 当条件。
	// 服务器端 RestartPlayer 是"先 SpawnActor（此时 BeginPlay 已经执行）再 Possess"，
	// 所以服务器上这个判断永远是 false；客户端的 BeginPlay 又是在属性（含 Controller）复制之后才调用，结果正好相反。
	if (!IsValid(Character))
	{
		Character = Cast<ABlasterCharacter>(GetOwner());
	}
	if (IsValid(Character))
	{
		if (const UCameraComponent* FollowCamera = Character->GetFollowCamera())
		{
			DefaultZoomedFOV = FollowCamera->FieldOfView > 0.f ? FollowCamera->FieldOfView : 90.f;
			CurrentZoomedFOV = DefaultZoomedFOV;
		}
		if (Character->HasAuthority())
		{
			InitializeWeaponCarriedAmmo();
		}
	}
}

static bool GSRCaptureAimActive = false;
static FVector GSRCaptureAimStart = FVector::ZeroVector;
static FVector GSRCaptureAimTarget = FVector::ZeroVector;

namespace SRCaptureAim
{
	void Set(const FVector& Start, const FVector& Target)
	{
		GSRCaptureAimStart = Start;
		GSRCaptureAimTarget = Target;
		GSRCaptureAimActive = true;
	}
	void Clear()
	{
		GSRCaptureAimActive = false;
	}
}

void UCombatComponent::TraceUnderCrosshair(FHitResult& HitResult)
{
	if (GSRCaptureAimActive)
	{
		HitResult = FHitResult();
		HitResult.Location = GSRCaptureAimTarget;
		HitResult.ImpactPoint = GSRCaptureAimTarget;
		HitResult.Normal = FVector::UpVector;
		HitResult.ImpactNormal = FVector::UpVector;
		return;
	}
	FVector TraceStartPoint;
	FVector TracedDirection;
	GetTraceStartDirection(TraceStartPoint, TracedDirection);
	if (TraceStartPoint != FVector::ZeroVector)
	{
		FVector TraceEndPoint = TraceStartPoint + TracedDirection * TRACE_LENGTH;
		if (bool bHit = GetWorld()->LineTraceSingleByChannel(HitResult, TraceStartPoint, TraceEndPoint, ECC_Visibility))
		{
		}
		else
		{
			HitResult.ImpactPoint = TraceEndPoint;
		}
	}
	// if (bScreenToWorld)
	// {
	// 	FVector TraceStartPoint = CrosshairWorldLocation;
	// 	if (IsValid(Character))
	// 	{
	// 		float DistanceCameraToCharacter = (Character->GetActorLocation() - TraceStartPoint).Size();
	// 		TraceStartPoint += (DistanceCameraToCharacter + 100.f) * CrosshairWorldDirection;
	// 		// DrawDebugSphere(GetWorld(),TraceStartPoint,16,12,FColor::Red);
	// 	}
	// 	FVector TraceEndPoint = CrosshairWorldLocation + CrosshairWorldDirection * TRACE_LENGTH;
	// 	if (bool bHit = GetWorld()->LineTraceSingleByChannel(HitResult, TraceStartPoint, TraceEndPoint, ECC_Visibility))
	// 	{
	// 	}
	// 	else
	// 	{
	// 		HitResult.ImpactPoint = TraceEndPoint;
	// 	}
	// }
}

void UCombatComponent::GetTraceStartDirection(FVector& OutStart, FVector& OutDirection) const
{
	OutStart = OutDirection = FVector::ZeroVector;
	if (GSRCaptureAimActive)
	{
		OutStart = GSRCaptureAimStart;
		OutDirection = (GSRCaptureAimTarget - GSRCaptureAimStart).GetSafeNormal();
		return;
	}
	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}
	if (ViewportSize.X <= 0 || ViewportSize.Y <= 0) return;
	FVector2D CrosshairLocation = FVector2D(ViewportSize.X / 2.f, ViewportSize.Y / 2.f);
	FVector CrosshairWorldLocation;
	bool bScreenToWorld = UGameplayStatics::DeprojectScreenToWorld(UGameplayStatics::GetPlayerController(this, 0),
	                                                               CrosshairLocation,
	                                                               CrosshairWorldLocation, OutDirection);
	if (bScreenToWorld)
	{
		OutStart = CrosshairWorldLocation;
		if (IsValid(Character))
		{
			float DistanceCameraToCharacter = (Character->GetActorLocation() - OutStart).Size();
			OutStart += (DistanceCameraToCharacter + 100.f) * OutDirection;
		}
	}
}


void UCombatComponent::OnRep_bIsAiming()
{
	if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->IsLocallyControlled())
	{
		bIsAiming = bIsPressedAiming;
	}
}

// Called every frame
void UCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                     FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Character && Character->IsLocallyControlled())
	{
		TraceUnderCrosshair(HitTarget);
		SetHUDCrosshairs(DeltaTime);
		ZoomedFOVInterp(DeltaTime);
	}
}

void UCombatComponent::ZoomedFOVInterp(float DeltaTime)
{
	if (!IsValid(Character)) return;

	UCameraComponent* FollowCamera = Character->GetFollowCamera();
	if (!IsValid(FollowCamera)) return;

	// 兜底：任何时候都不允许把 FOV 设成 0（引擎会把 0 夹到 0.001°，画面等于超级长焦）
	if (DefaultZoomedFOV <= 0.f)
	{
		DefaultZoomedFOV = FMath::Clamp(FollowCamera->FieldOfView, 60.f, 110.f);
		CurrentZoomedFOV = DefaultZoomedFOV;
	}

	const bool bZoom = bIsAiming && IsValid(EquippedWeapon);
	const float TargetFOV = bZoom ? FMath::Max(5.f, EquippedWeapon->GetZoomedFOV()) : DefaultZoomedFOV;
	const float InterpSpeed = bZoom ? FMath::Max(1.f, EquippedWeapon->GetZoomInterpSpeed()) : ZoomedInterpSpeed;

	CurrentZoomedFOV = FMath::FInterpTo(CurrentZoomedFOV, TargetFOV, DeltaTime, InterpSpeed);
	FollowCamera->SetFieldOfView(CurrentZoomedFOV);
}

bool UCombatComponent::CanFire()
{
	if (!IsValid(EquippedWeapon)) return false;
	if (bIslocallyReload) return false;

	return bIsCanFire && !EquippedWeapon->IsLocalEmpty() && (CombatState == ECombatState::ECS_Unoccupied || (CombatState
		== ECombatState::ECS_Reloading && EquippedWeapon->GetWeaponType() ==
		EWeaponType::EWT_Shotgun));
}

ABlasterCharacter* UCombatComponent::GetBlasterCharacter()
{
	if (!IsValid(Character))
	{
		Character = Cast<ABlasterCharacter>(GetOwner());
	}
	return Character;
}

ABlasterPlayerController* UCombatComponent::GetBlasterController()
{
	if (!IsValid(Controller))
	{
		if (IsValid(GetBlasterCharacter()))
		{
			Controller = Cast<ABlasterPlayerController>(GetBlasterCharacter()->GetController());
		}
	}
	return Controller;
}


void UCombatComponent::SetHUDCrosshairs(float DeltaTime)
{
	if (!IsValid(Character) || !IsValid(Character->GetController())) return;


	Controller = (Controller == nullptr) ? Cast<ABlasterPlayerController>(Character->GetController()) : Controller;
	if (IsValid(Controller))
	{
		HUD = HUD == nullptr ? Cast<ABlasterHUD>(Controller->GetHUD()) : HUD;
		if (IsValid(HUD))
		{
			if (IsValid(EquippedWeapon))
			{
				HUDPackage.CrosshairsCenter = EquippedWeapon->CrosshairCenter;
				HUDPackage.CrosshairsLeft = EquippedWeapon->CrosshairLeft;
				HUDPackage.CrosshairsRight = EquippedWeapon->CrosshairRight;
				HUDPackage.CrosshairsTop = EquippedWeapon->CrosshairTop;
				HUDPackage.CrosshairsBottom = EquippedWeapon->CrosshairBottom;
			}
			else
			{
				HUDPackage.CrosshairsCenter = nullptr;
				HUDPackage.CrosshairsLeft = nullptr;
				HUDPackage.CrosshairsRight = nullptr;
				HUDPackage.CrosshairsTop = nullptr;
				HUDPackage.CrosshairsBottom = nullptr;
			}


			FVector2D WalkSpeedRange(0.f, Character->GetCharacterMovement()->MaxWalkSpeed);
			FVector2D VelocityMultiplierRange(0.f, 1.f);
			FVector Velocity = Character->GetVelocity();
			Velocity.Z = 0.f;
			CrosshairVelocityFactor = FMath::GetMappedRangeValueClamped(WalkSpeedRange, VelocityMultiplierRange,
			                                                            Velocity.Size());

			if (Character->GetCharacterMovement()->IsFalling())
			{
				CrosshairInAirFactor = FMath::FInterpTo(CrosshairInAirFactor, 1.55f, DeltaTime, 30.f);
			}
			else
			{
				CrosshairInAirFactor = FMath::FInterpTo(CrosshairInAirFactor, 0.f, DeltaTime, 30.f);
			}

			if (bIsAiming)
			{
				CrosshairAimingFactor = FMath::FInterpTo(CrosshairAimingFactor, 0.58f, DeltaTime, 30.f);
			}
			else
			{
				CrosshairAimingFactor = FMath::FInterpTo(CrosshairAimingFactor, 0.f, DeltaTime, 30.f);
			}

			CrosshairFireFactor = FMath::FInterpTo(CrosshairFireFactor, 0.f, DeltaTime, 10.f);

			HUDPackage.CrosshairSpread = 0.5f + CrosshairVelocityFactor + CrosshairInAirFactor - CrosshairAimingFactor +
				CrosshairFireFactor;
			HUD->SetCrosshairHUDPackage(HUDPackage);
		}
	}
}


void UCombatComponent::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UCombatComponent, EquippedWeapon);
	DOREPLIFETIME(UCombatComponent, SecondaryWeapon);
	DOREPLIFETIME(UCombatComponent, TheFlag);
	DOREPLIFETIME(UCombatComponent, bIsAiming);
	DOREPLIFETIME(UCombatComponent, CombatState);
	DOREPLIFETIME(UCombatComponent, Grenades);
	DOREPLIFETIME(UCombatComponent, bIsHostGrenade);
	DOREPLIFETIME(UCombatComponent, bIsHoldingFlag);
	DOREPLIFETIME_CONDITION(UCombatComponent, CarriedAmmoAmount, COND_OwnerOnly);
}


void UCombatComponent::FireButtonPressed(bool bPressed)
{
	bFireButtonPressed = bPressed;
	if (bPressed && IsValid(EquippedWeapon) && EquippedWeapon->GetAmmoAmount() <= 0)
	{
		if (CarriedAmmoAmount <= 0)
		{
			EquippedWeapon->PlayEmptySound();
		}
		else
		{
			Reload();
		}
		return;
	}
	if (IsValid(Character) && IsValid(EquippedWeapon))
	{
		if (bPressed)
		{
			FireStart();
		}
		else
		{
			HUDPackage.CrosshairColor = FLinearColor::White;
		}
	}
}

void UCombatComponent::Reload()
{
	if (CarriedAmmoAmount > 0 && CombatState == ECombatState::ECS_Unoccupied && IsValid(EquippedWeapon) && !
		EquippedWeapon->IsLocalFull() && !bIslocallyReload)
	{
		Server_Reload();
		HandleReload();
		bIslocallyReload = true;
	}
}

void UCombatComponent::Server_Reload_Implementation()
{
	if (AmountToReload() <= 0) return;
	CombatState = ECombatState::ECS_Reloading;
	if (IsValid(GetBlasterCharacter()) && !GetBlasterCharacter()->IsLocallyControlled())
	{
		HandleReload();
	}
}

void UCombatComponent::OnRep_CombatState(ECombatState LastCombatState)
{
	StopMontageAnim(LastCombatState);
	if (CombatState == ECombatState::ECS_Reloading)
	{
		if (IsValid(GetBlasterCharacter()) && !GetBlasterCharacter()->IsLocallyControlled())
		{
			HandleReload();
		}
	}
	else if (CombatState == ECombatState::ECS_Unoccupied)
	{
		if (bFireButtonPressed)
		{
			FireStart();
		}
	}
	else if (CombatState == ECombatState::ECS_ThrowingGrenade)
	{
		if (IsValid(GetBlasterCharacter()) && !GetBlasterCharacter()->IsLocallyControlled())
		{
			GetBlasterCharacter()->PlayThrowingGrenadeAnimMontage();
			AttachLeftWeapon(EquippedWeapon);
			ShowAttachGrenade(true);
		}
	}
	else if (CombatState == ECombatState::ECS_SwappingWeapons)
	{
		if (GetBlasterCharacter() && !GetBlasterCharacter()->IsLocallyControlled())
		{
			GetBlasterCharacter()->PlaySwapWeaponAnimMontage();
		}
	}
}


void UCombatComponent::HandleReload()
{
	if (IsValid(GetBlasterCharacter()))
	{
		GetBlasterCharacter()->PlayReloadAnimMontage();
	}
}

int32 UCombatComponent::AmountToReload()
{
	if (IsValid(EquippedWeapon))
	{
		int32 RoomToMag = EquippedWeapon->GetMagCapacity() - EquippedWeapon->GetAmmoAmount();
		if (CarriedAmmoAmountMap.Contains(EquippedWeapon->GetWeaponType()))
		{
			int32 Least = FMath::Min(RoomToMag, CarriedAmmoAmountMap[EquippedWeapon->GetWeaponType()]);
			return FMath::Clamp(RoomToMag, 0, Least);
		}
	}
	return 0;
}

void UCombatComponent::UpdateAmountValues()
{
	if (IsValid(EquippedWeapon))
	{
		int32 ReloadAmount = AmountToReload();
		if (ReloadAmount > 0)
		{
			CarriedAmmoAmountMap[EquippedWeapon->GetWeaponType()] -= ReloadAmount;
			CarriedAmmoAmount = CarriedAmmoAmountMap[EquippedWeapon->GetWeaponType()];
			EquippedWeapon->AddAmount(ReloadAmount);
			if (IsValid(GetBlasterController()))
			{
				GetBlasterController()->SetHUDCarriedAmmo(CarriedAmmoAmount);
				GetBlasterController()->SetHUDWeaponAmmo(EquippedWeapon->GetAmmoAmount());
			}
		}
	}
}

void UCombatComponent::UpdateShotgunAmountValues()
{
	if (IsValid(EquippedWeapon) && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_Shotgun)
	{
		int32 ReloadAmount = AmountToReload();
		if (ReloadAmount > 0)
		{
			CarriedAmmoAmountMap[EWeaponType::EWT_Shotgun] -= 1;
			CarriedAmmoAmount = CarriedAmmoAmountMap[EWeaponType::EWT_Shotgun];
			EquippedWeapon->AddAmount(1);
			if (IsValid(GetBlasterController()))
			{
				GetBlasterController()->SetHUDCarriedAmmo(CarriedAmmoAmount);
				GetBlasterController()->SetHUDWeaponAmmo(EquippedWeapon->GetAmmoAmount());
			}
			if (EquippedWeapon->IsFull() || CarriedAmmoAmount == 0)
			{
				JumpShotgunReloadEnd();
			}
		}
	}
}

void UCombatComponent::JumpShotgunReloadEnd()
{
	if (IsValid(EquippedWeapon) && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_Shotgun && CombatState ==
		ECombatState::ECS_Reloading)
	{
		if (IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetAnimInstance()))
		{
			GetBlasterCharacter()->GetAnimInstance()->Montage_JumpToSection(FName("ShotgunEnd"));
			CombatState = ECombatState::ECS_Unoccupied;
		}
	}
}

void UCombatComponent::ThrowingGrenade()
{
	if (Grenades == 0) return;
	if (CombatState != ECombatState::ECS_Unoccupied) return;
	if (!IsValid(EquippedWeapon)) return;
	CombatState = ECombatState::ECS_ThrowingGrenade;
	if (IsValid(GetBlasterCharacter()))
	{
		GetBlasterCharacter()->PlayThrowingGrenadeAnimMontage();
		AttachLeftWeapon(EquippedWeapon);
		ShowAttachGrenade(true);
		if (!GetBlasterCharacter()->HasAuthority())
		{
			Server_ThrowingGrenade();
		}
		if (GetBlasterCharacter()->HasAuthority())
		{
			Grenades = FMath::Clamp(Grenades - 1, 0, MaxGrenades);
			UpdateGrenadesHUD();
		}
	}
}

void UCombatComponent::TrowingGrenadeFinish()
{
	CombatState = ECombatState::ECS_Unoccupied;
	AttachRightWeapon(EquippedWeapon);
}

void UCombatComponent::LaunchGrenade()
{
	ShowAttachGrenade(false);
	if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->IsLocallyControlled())
	{
		Server_LaunchGrenade(HitTarget.ImpactPoint);
	}
}

void UCombatComponent::PauseGrenade()
{
	if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->GetIsTrowingGrenadePressed())
	{
		SetIsHostGrenade(true);
		GetBlasterCharacter()->PauseThrowingGrenadeAnimMontage();
	}
}


void UCombatComponent::AddWeaponAmmo(EWeaponType InType, int32 InAmmoCount)
{
	if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->HasAuthority())
	{
		CarriedAmmoAmountMap[InType] = FMath::Clamp(CarriedAmmoAmountMap[InType] + InAmmoCount, 0, MaxCarryAmmo);
		UpdateCarriedAmmoAmount();
		if (IsValid(EquippedWeapon) && EquippedWeapon->GetWeaponType() == InType && EquippedWeapon->IsEmpty())
		{
			Reload();
		}
	}
}

void UCombatComponent::InitializeSpeed(float InBaseSpeed, float InCrouchSpeed)
{
	BaseSpeed = InBaseSpeed;
	BaseSpeedCrouch = InCrouchSpeed;
}

void UCombatComponent::Server_LaunchGrenade_Implementation(const FVector_NetQuantize& TargetPoint)
{
	if (IsValid(GetBlasterCharacter()) && IsValid(
		GetBlasterCharacter()->GetGrenadeMesh()) && IsValid(GrenadeProjectileClass))
	{
		const FVector StartPoint = GetBlasterCharacter()->GetGrenadeMesh()->GetComponentLocation();
		const FVector ToTarget = TargetPoint - StartPoint;
		if (GetWorld())
		{
			FActorSpawnParameters SpawnInfo;
			SpawnInfo.Instigator = GetBlasterCharacter();
			SpawnInfo.Owner = GetBlasterCharacter();
			GetWorld()->SpawnActor<
				AProjectileActor>(GrenadeProjectileClass, StartPoint, ToTarget.Rotation(), SpawnInfo);
		}
	}
}

void UCombatComponent::Server_ThrowingGrenade_Implementation()
{
	if (Grenades == 0) return;
	CombatState = ECombatState::ECS_ThrowingGrenade;
	if (IsValid(GetBlasterCharacter()))
	{
		GetBlasterCharacter()->PlayThrowingGrenadeAnimMontage();
		AttachLeftWeapon(EquippedWeapon);
		ShowAttachGrenade(true);
		Grenades = FMath::Clamp(Grenades - 1, 0, MaxGrenades);
		UpdateGrenadesHUD();
	}
}


void UCombatComponent::FinishReload()
{
	bIslocallyReload = false;
	if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->HasAuthority())
	{
		CombatState = ECombatState::ECS_Unoccupied;
		UpdateAmountValues();
	}
	if (IsValid(EquippedWeapon))
	{
		EquippedWeapon->PlayReloadSound();
	}
	if (bFireButtonPressed)
	{
		FireStart();
	}
}

void UCombatComponent::FinishShotgunReload()
{
	bIslocallyReload = false;
	if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->HasAuthority())
	{
		if (IsValid(EquippedWeapon) && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_Shotgun)
		{
			UpdateShotgunAmountValues();
		}
	}
}

void UCombatComponent::FireButtonOngoing()
{
	FHitResult HitResult;
	TraceUnderCrosshair(HitResult);
	if (HitResult.GetActor() && HitResult.GetActor()->Implements<UInteractWithCrosshairsInterface>())
	{
		HUDPackage.CrosshairColor = FLinearColor::Red;
	}
	else
	{
		HUDPackage.CrosshairColor = FLinearColor::White;
	}
	if (IsValid(EquippedWeapon))
	{
		EquippedWeapon->ForecastAmount--;
		EquippedWeapon->Sequence++;
		CrosshairFireFactor = FMath::Clamp(CrosshairFireFactor + 0.75f, 0.f, 5.f);

		switch (EquippedWeapon->GetFireType())
		{
		case EFireType::EFT_Projectile:
			ProjectileFire(HitResult.ImpactPoint);
			break;
		case EFireType::EFT_HitScan:
			HitScanFire(HitResult.ImpactPoint);
			break;
		case EFireType::EFT_Shotgun:
			ShotgunFire(HitResult.ImpactPoint);
			break;
		default: break;
		}
	}
	// 不要在客户端扣弹：AmmoAmount 是 Replicated 的权威数据，权威扣减统一在
	// Server_Fire_Implementation 里做；客户端本地改一次 + 服务器再改一次 = 一发两弹，
	// 而且本地脏值在服务器未变化时不会被复制纠正，会永久错位。
	// 客户端 HUD 由 OnRep_AmmoAmount -> SetHUDWeaponAmmo 更新。
}


void UCombatComponent::ProjectileFire(const FVector& HitTargetPoint)
{
	const FVector HitPoint = EquippedWeapon->ShouldUseScatter()
		                         ? EquippedWeapon->TraceEndWithScatter(HitTargetPoint)
		                         : HitTargetPoint;
	Server_Fire(FVector::ZeroVector, HitPoint);
	Local_Fire(HitPoint);
}

void UCombatComponent::HitScanFire(const FVector& HitTargetPoint)
{
	const FVector HitPoint = EquippedWeapon->ShouldUseScatter()
		                         ? EquippedWeapon->TraceEndWithScatter(HitTargetPoint)
		                         : HitTargetPoint;
	FVector TraceStartPoint;
	FVector TraceDirection;
	GetTraceStartDirection(TraceStartPoint, TraceDirection);
	Local_Fire(HitPoint);
	Server_Fire(TraceStartPoint, HitPoint);
}

void UCombatComponent::ShotgunFire(const FVector& HitTargetPoint)
{
	if (!IsValid(GetBlasterCharacter())) return;
	AShotgunWeapon* Shotgun = Cast<AShotgunWeapon>(EquippedWeapon);
	if (!IsValid(Shotgun)) return;
	if (!IsValid(Shotgun->GetWeaponMesh())) return;
	const USkeletalMeshSocket* MuzzleSocket = Shotgun->GetWeaponMesh()->GetSocketByName(FName("MuzzleFlash"));
	if (!IsValid(MuzzleSocket)) return;

	FShotgunFireParams ShotgunParams;
	ShotgunParams.TraceStartPoint = MuzzleSocket->GetSocketLocation(Shotgun->GetWeaponMesh());
	ShotgunParams.HitTargetPoint = HitTargetPoint;
	ShotgunParams.ShotIndex = static_cast<uint16>(++ShotIndex);
	ShotgunParams.Seed = BuildShotgunSeed(ShotgunParams);

	Local_ShotgunFire(ShotgunParams);
	Server_ShotgunFire(ShotgunParams);
}

void UCombatComponent::FireStart()
{
	if (!CanFire() || !bFireButtonPressed) return;
	if (!IsValid(Character) || !IsValid(EquippedWeapon)) return;
	bIsCanFire = false;
	if (UWorld* World = GetWorld())
	{
		FireButtonOngoing();
		World->GetTimerManager().SetTimer(FireTimerHandle, this, &UCombatComponent::FireFinish,
		                                  EquippedWeapon->GetFiringRate());
	}
}

void UCombatComponent::FireFinish()
{
	bIsCanFire = true;
	if (IsValid(GetBlasterCharacter()) && !GetBlasterCharacter()->GetIsElim())
	{
		if (IsValid(EquippedWeapon))
		{
			if (EquippedWeapon->GetIsAutomatic() && bFireButtonPressed)
			{
				FireStart();
			}

			if (EquippedWeapon->IsLocalEmpty())
			{
				Reload();
			}
		}
	}
}


void UCombatComponent::Server_ShotgunFire_Implementation(const FShotgunFireParams& Params)
{
	if (Params.ShotIndex != static_cast<uint16>(LastAcceptedShotIndex + 1)) return;
	LastAcceptedShotIndex = Params.ShotIndex;
	if (!IsValid(EquippedWeapon) || EquippedWeapon->IsEmpty()) return;
	AShotgunWeapon* Shotgun = Cast<AShotgunWeapon>(EquippedWeapon);
	if (!IsValid(Shotgun)) return;
	EquippedWeapon->SpendAmmo();
	CombatState = ECombatState::ECS_Unoccupied;

	const int32 AuthSeed = BuildShotgunSeed(Params);
	const bool bIsServerRewind = EquippedWeapon->GetUseServerRewind()
		&& IsValid(GetBlasterController()) && !GetBlasterController()->CheckIsHighPing();

	TArray<FVector_NetQuantize> HitTargetPoints;
	Shotgun->ShotgunTraceEndWithScatter(Params.TraceStartPoint, Params.HitTargetPoint, AuthSeed, HitTargetPoints);

	if (bIsServerRewind)
	{
		if (IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetLagCompensationComponent()))
		{
			const float HitTime = GetWorld()->GetTimeSeconds()
				- UCombatFunctionLibrary::GetOWTTTime(GetBlasterCharacter());
			TArray<FServerSideRewindResult> RewindResults = GetBlasterCharacter()->GetLagCompensationComponent()
				->ServerFireSideCheckPoints(Params.TraceStartPoint, HitTargetPoints, HitTime);
			GetBlasterCharacter()->GetLagCompensationComponent()->ApplyHitActorDamageResults(RewindResults);
		}
	}
	else
	{
		// 降级: 服务器当前帧判定, 与 hitscan 的 HasAuthority() && !IsServerRewind 同义
		Shotgun->ResolveDamageByCurrentFrame(Params.TraceStartPoint, HitTargetPoints);
	}

	FShotgunFireParams OutParams = Params;
	OutParams.Seed = AuthSeed;
	Multicast_ShotgunFire(OutParams);
}

void UCombatComponent::Multicast_ShotgunFire_Implementation(const FShotgunFireParams& Params)
{
	if (IsValid(GetBlasterCharacter()) && Character->IsLocallyControlled()) return;
	Local_ShotgunFire(Params);
}

void UCombatComponent::Local_ShotgunFire(const FShotgunFireParams& Params)
{
	AShotgunWeapon* Shotgun = Cast<AShotgunWeapon>(EquippedWeapon);
	if (!IsValid(Shotgun) || !IsValid(GetBlasterCharacter())) return;
	if (CombatState == ECombatState::ECS_Unoccupied || CombatState == ECombatState::ECS_Reloading)
	{
		TArray<FVector_NetQuantize> HitTargetPoints;
		Shotgun->ShotgunTraceEndWithScatter(Params.TraceStartPoint, Params.HitTargetPoint, Params.Seed,
		                                    HitTargetPoints);

		Character->PlayFireAnimMontage(bIsAiming);
		Shotgun->ShotgunFire(Params.TraceStartPoint, HitTargetPoints);
		CombatState = ECombatState::ECS_Unoccupied;
		EquippedWeapon->SetHUDWeaponAmmo();
	}
}

int32 UCombatComponent::BuildShotgunSeed(const FShotgunFireParams& Params)
{
	const uint32 PlayerId = IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetPlayerState())
		                        ? GetBlasterCharacter()->GetPlayerState()->GetPlayerId()
		                        : 0u;
	return UCombatFunctionLibrary::DeriveShotgunSeed(PlayerId, Params.ShotIndex);
}


void UCombatComponent::Server_Fire_Implementation(const FVector_NetQuantize TracePoint,
                                                  const FVector_NetQuantize HitTargetPoint)
{
	if (!IsValid(EquippedWeapon) || EquippedWeapon->IsEmpty()) return;
#if !UE_BUILD_SHIPPING
	UE_LOG(LogTemp, Display, TEXT("SRCAPTURE ServerFire t=%.4f owtt=%.4f start=%s hit=%s"),
		GetWorld()->GetTimeSeconds(), UCombatFunctionLibrary::GetOWTTTime(GetBlasterCharacter()),
		*TracePoint.ToString(), *HitTargetPoint.ToString());
#endif
	EquippedWeapon->SpendAmmo();
	CombatState = ECombatState::ECS_Unoccupied;
	const bool IsServerRewind = EquippedWeapon->GetUseServerRewind() && IsValid(GetBlasterController()) && !
		GetBlasterController()->CheckIsHighPing();
	if (IsServerRewind)
	{
		if (IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetLagCompensationComponent()))
		{
			if (IsValid(GetBlasterController()))
			{
				float HitTime = GetWorld()->GetTimeSeconds() - UCombatFunctionLibrary::GetOWTTTime(
					GetBlasterCharacter());
				FServerSideRewindResult CheckResult = GetBlasterCharacter()->GetLagCompensationComponent()->
				                                                             ServerFireSideCheck(
					                                                             TracePoint, HitTargetPoint, HitTime);
				GetBlasterCharacter()->GetLagCompensationComponent()->ApplyHitActorDamageResult(CheckResult);
				Multicast_RewindFire(CheckResult);
			}
		}
	}
	else
	{
		Multicast_Fire(HitTargetPoint);
	}
}


void UCombatComponent::Multicast_RewindFire_Implementation(const FServerSideRewindResult& RewindResult)
{
	if (IsValid(Character) && Character->IsLocallyControlled()) return;
	// if (RewindResult.HitConfirm)
	// {
	// 	RewindResult.HitActor->PlayHitReactAnimMontage();
	// }
	Local_Fire(RewindResult.HitPoint);
}


void UCombatComponent::Local_Fire(const FVector& HitTargetPoint) const
{
	if (IsValid(Character) && IsValid(EquippedWeapon) && CombatState == ECombatState::ECS_Unoccupied)
	{
		Character->PlayFireAnimMontage(bIsAiming);
		EquippedWeapon->Fire(HitTargetPoint);
		EquippedWeapon->SetHUDWeaponAmmo();
	}
}


void UCombatComponent::Multicast_Fire_Implementation(const FVector_NetQuantize& HitTargetPoint)
{
	if (IsValid(Character) && Character->IsLocallyControlled()) return;
	Local_Fire(HitTargetPoint);
}


void UCombatComponent::OnRep_CarriedAmmoAmount()
{
	if (IsValid(GetBlasterController()))
	{
		GetBlasterController()->SetHUDCarriedAmmo(CarriedAmmoAmount);
	}

	if (IsValid(EquippedWeapon) && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_Shotgun && CombatState ==
		ECombatState::ECS_Reloading)
	{
		if (CarriedAmmoAmount == 0)
		{
			JumpShotgunReloadEnd();
		}
	}
}

void UCombatComponent::UpdateCharacterSpeed()
{
	if (IsValid(Character) && IsValid(Character->GetCharacterMovement()))
	{
		if (bIsAiming)
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = BaseSpeed * AimingSpeedRate;
			Character->GetCharacterMovement()->MaxWalkSpeedCrouched = BaseSpeedCrouch * AimingSpeedRate;
		}
		else if (IsValid(EquippedWeapon))
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = BaseSpeed * EquippedSpeedRate;
			Character->GetCharacterMovement()->MaxWalkSpeedCrouched = BaseSpeedCrouch * EquippedSpeedRate;
		}
		else
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = BaseSpeed;
			Character->GetCharacterMovement()->MaxWalkSpeedCrouched = BaseSpeedCrouch;
		}
	}
}


void UCombatComponent::EquipWeapon(AWeaponBase* WeaponToEquip)
{
	if (!IsValid(Character) || !IsValid(WeaponToEquip)) return;
	if (WeaponToEquip->GetWeaponType() == EWeaponType::EWT_Flag)
	{
		GetBlasterCharacter()->Crouch();
		TheFlag = WeaponToEquip;
		OnEquipFlagWeapon();
		bIsHoldingFlag = true;
	}
	else
	{
		if (IsValid(EquippedWeapon) && SecondaryWeapon == nullptr)
		{
			EquipSecondaryWeapon(WeaponToEquip);
		}
		else
		{
			EquipPrimaryWeapon(WeaponToEquip);
		}
	}
}

void UCombatComponent::OnRep_IsHoldingFlag()
{
	if (bIsHoldingFlag && Character && Character->IsLocallyControlled())
	{
		Character->Crouch();
	}
}

void UCombatComponent::EquipPrimaryWeapon(AWeaponBase* InWeapon)
{
	if (CombatState != ECombatState::ECS_Unoccupied) return;
	DropEquippedWeapon();
	EquippedWeapon = InWeapon;
	OnEquippedWeapon();
	UpdateEquippedWeaponIconTitle();
	UpdateCarriedAmmoAmount();
	// ReloadEmptyWeapon();
}

void UCombatComponent::EquipSecondaryWeapon(AWeaponBase* InWeaponBase)
{
	if (IsValid(SecondaryWeapon)) return;
	SecondaryWeapon = InWeaponBase;
	OnEquipSecondaryWeapon();
}

void UCombatComponent::OnRep_EquippedWeapon(AWeaponBase* PreviousWeapon)
{
	if (!IsValid(EquippedWeapon) && IsValid(PreviousWeapon) && IsValid(Character)
		&& Character->IsLocallyControlled() && PreviousWeapon->GetWeaponType() == EWeaponType::EWT_SniperRifle)
	{
		Character->ShowSniperScopeWidget(false);
	}
	OnEquippedWeapon();
}

void UCombatComponent::OnRep_SecondaryWeapon()
{
	OnEquipSecondaryWeapon();
}

void UCombatComponent::OnRep_TheFlag()
{
	OnEquipFlagWeapon();
}

void UCombatComponent::OnEquippedWeapon()
{
	if (!IsValid(EquippedWeapon) || !IsValid(Character)) return;
	EquippedWeapon->SetEquipState(EWeaponState::EWS_Equipped);
	AttachRightWeapon(EquippedWeapon);
	EquippedWeapon->SetOwner(Character);
	EquippedWeapon->SetHUDWeaponAmmo();
	EquippedWeapon->PlayEquippedSound();
	UpdateCharacterSpeed();
	Character->bUseControllerRotationYaw = true;
	Character->GetCharacterMovement()->bOrientRotationToMovement = false;
}

void UCombatComponent::OnEquipSecondaryWeapon() const
{
	if (!IsValid(SecondaryWeapon) || !IsValid(Character)) return;
	SecondaryWeapon->SetEquipState(EWeaponState::EWS_EquippedSecondary);
	AttachBackpack(SecondaryWeapon);
	SecondaryWeapon->SetOwner(Character);
	SecondaryWeapon->PlayEquippedSound();
}

void UCombatComponent::OnEquipFlagWeapon()
{
	if (!IsValid(TheFlag) || !IsValid(Character)) return;
	TheFlag->SetEquipState(EWeaponState::EWS_Equipped);
	AttachLeftFlag(TheFlag);
	TheFlag->SetOwner(Character);
}


void UCombatComponent::SwapWeapon()
{
	if (ShouldSwapWeapon() && IsValid(Character) && Character->HasAuthority())
	{
		StopMontageAnim(CombatState);
		Character->PlaySwapWeaponAnimMontage();
		CombatState = ECombatState::ECS_SwappingWeapons;
		Character->bFinishedSwapping = false;
	}
}

void UCombatComponent::FinishSwapWeapon()
{
	if (IsValid(GetBlasterCharacter()))
	{
		if (GetBlasterCharacter()->HasAuthority())
		{
			CombatState = ECombatState::ECS_Unoccupied;
		}
		GetBlasterCharacter()->bFinishedSwapping = true;
		bIslocallyReload = false;
	}
}

void UCombatComponent::AnimSwapAttachWeapon()
{
	if (!IsValid(EquippedWeapon) || !IsValid(SecondaryWeapon)) return;
	SecondaryWeapon->PlayEquippedSound();

	if (!IsValid(GetBlasterCharacter()) || !GetBlasterCharacter()->HasAuthority()) return;
	SwapAttachWeapon();
}

void UCombatComponent::SwapAttachWeapon()
{
	if (!IsValid(EquippedWeapon) || !IsValid(SecondaryWeapon)) return;
	AWeaponBase* TempWeapon = EquippedWeapon;
	EquippedWeapon = SecondaryWeapon;
	SecondaryWeapon = TempWeapon;

	EquippedWeapon->SetEquipState(EWeaponState::EWS_Equipped);
	AttachRightWeapon(EquippedWeapon);
	EquippedWeapon->SetHUDWeaponAmmo();
	EquippedWeapon->PlayEquippedSound();
	UpdateCharacterSpeed();
	UpdateEquippedWeaponIconTitle();
	UpdateCarriedAmmoAmount();

	SecondaryWeapon->SetEquipState(EWeaponState::EWS_EquippedSecondary);
	AttachBackpack(SecondaryWeapon);
}

bool UCombatComponent::ShouldSwapWeapon() const
{
	return IsValid(EquippedWeapon)
		&& IsValid(SecondaryWeapon)
		&& CombatState != ECombatState::ECS_SwappingWeapons;
}

void UCombatComponent::StopMontageAnim(ECombatState LastCombatState)
{
	if (!IsValid(GetBlasterCharacter())) return;
	// A replicated transition already contains the new state. Only cancel the old one.
	if (CombatState == LastCombatState && (LastCombatState == ECombatState::ECS_Reloading
		|| LastCombatState == ECombatState::ECS_ThrowingGrenade))
	{
		CombatState = ECombatState::ECS_Unoccupied;
	}
	if (LastCombatState == ECombatState::ECS_Reloading)
	{
		Character->StopReloadAnimMontage();
	}
	else if (LastCombatState == ECombatState::ECS_ThrowingGrenade)
	{
		Character->StopThrowingGrenadeAnimMontage();
	}
}


float UCombatComponent::GetCurrentEquippedWeaponDamage(bool bIsHead) const
{
	if (IsValid(EquippedWeapon) && Cast<AHitScanWeapon>(EquippedWeapon))
	{
		return bIsHead ? EquippedWeapon->HeadDamage : EquippedWeapon->Damage;
	}
	return 0.f;
}


void UCombatComponent::OnRep_HostGrenade()
{
	if (IsValid(Character))
	{
		if (bIsHostGrenade)
		{
			Character->PauseThrowingGrenadeAnimMontage();
		}
		else
		{
			Character->ResumeThrowingGrenadeAnimMontage();
		}
	}
}

void UCombatComponent::Server_SendHostGrenade_Implementation(bool IsHost)
{
	bIsHostGrenade = IsHost;
	if (IsValid(GetBlasterCharacter()))
	{
		if (bIsHostGrenade)
		{
			GetBlasterCharacter()->PauseThrowingGrenadeAnimMontage();
		}
		else
		{
			GetBlasterCharacter()->ResumeThrowingGrenadeAnimMontage();
		}
	}
}

void UCombatComponent::SetIsHostGrenade(bool IsHost)
{
	bIsHostGrenade = IsHost;
	if (IsValid(GetBlasterCharacter()) && !GetBlasterCharacter()->HasAuthority())
	{
		Server_SendHostGrenade(IsHost);
	}
}


void UCombatComponent::DropEquippedWeapon()
{
	if (IsValid(EquippedWeapon))
	{
		if (GetBlasterCharacter() && GetBlasterCharacter()->IsLocallyControlled())
		{
			if (EquippedWeapon && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_SniperRifle
				&& bIsAiming)
			{
				GetBlasterCharacter()->ShowSniperScopeWidget(false);
			}
			GetBlasterCharacter()->ResetMouseAimingRate();
		}
		EquippedWeapon->Dropped();
	}
}

void UCombatComponent::AttachRightWeapon(AActor* AttachToActor) const
{
	if (IsValid(Character) && IsValid(Character->GetMesh()) && IsValid(AttachToActor))
	{
		const FName SocketName(TEXT("RightHandSocket"));
		if (Character->GetMesh()->GetSocketByName(SocketName))
		{
			AttachToActor->AttachToComponent(
				Character->GetMesh(),
				FAttachmentTransformRules::SnapToTargetIncludingScale,
				SocketName);
		}
	}
}

void UCombatComponent::AttachLeftWeapon(AActor* AttachToActor) const
{
	if (IsValid(Character) && IsValid(Character->GetMesh()) && IsValid(AttachToActor))
	{
		FName SocketName(TEXT("LeftHandSocket"));
		if (AWeaponBase* WeaponActor = Cast<AWeaponBase>(AttachToActor))
		{
			SocketName = WeaponActor->GetThrowHandSockName();
		}

		if (Character->GetMesh()->GetSocketByName(SocketName))
		{
			AttachToActor->AttachToComponent(
				Character->GetMesh(),
				FAttachmentTransformRules::SnapToTargetIncludingScale,
				SocketName);
		}
	}
}

void UCombatComponent::AttachLeftFlag(AActor* AttachToActor)
{
	if (IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetMesh()) && IsValid(AttachToActor))
	{
		FName SocketName = FName("FlagSocket");
		if (const USkeletalMeshSocket* FlagSocket = Character->GetMesh()->GetSocketByName(SocketName))
		{
			FlagSocket->AttachActor(AttachToActor, Character->GetMesh());
		}
	}
}

void UCombatComponent::AttachBackpack(AActor* AttachToActor) const
{
	if (IsValid(Character) && IsValid(Character->GetMesh()) && IsValid(AttachToActor))
	{
		FName SocketName = FName("BackpackSocket");
		if (const USkeletalMeshSocket* BackpackSocket = Character->GetMesh()->GetSocketByName(SocketName))
		{
			BackpackSocket->AttachActor(AttachToActor, Character->GetMesh());
		}
	}
}

void UCombatComponent::ReloadEmptyWeapon()
{
	if (IsValid(EquippedWeapon) && EquippedWeapon->IsEmpty())
	{
		Reload();
	}
}

void UCombatComponent::UpdateCarriedAmmoAmount()
{
	if (IsValid(EquippedWeapon))
	{
		if (CarriedAmmoAmountMap.Contains(EquippedWeapon->GetWeaponType()))
		{
			CarriedAmmoAmount = CarriedAmmoAmountMap[EquippedWeapon->GetWeaponType()];
			if (IsValid(GetBlasterController()))
			{
				GetBlasterController()->SetHUDCarriedAmmo(CarriedAmmoAmount);
			}
		}
	}
}

void UCombatComponent::UpdateEquippedWeaponIconTitle()
{
	if (IsValid(EquippedWeapon) && IsValid(GetBlasterController()))
	{
		GetBlasterController()->SetHUDWeaponIconTitle(EquippedWeapon);
	}
}

void UCombatComponent::ShowAttachGrenade(bool bShow)
{
	if (IsValid(GetBlasterCharacter()) && IsValid(GetBlasterCharacter()->GetGrenadeMesh()))
	{
		GetBlasterCharacter()->GetGrenadeMesh()->SetVisibility(bShow);
	}
}


void UCombatComponent::SetIsAiming(bool InIsAiming)
{
	bIsAiming = InIsAiming;
	Server_SetIsAiming(InIsAiming);
	UpdateCharacterSpeed();
	if (GetBlasterCharacter() && EquippedWeapon && EquippedWeapon->GetWeaponType() == EWeaponType::EWT_SniperRifle)
	{
		GetBlasterCharacter()->ShowSniperScopeWidget(InIsAiming);
		if (InIsAiming)
		{
			GetBlasterCharacter()->SetMouseAimingRate(EquippedWeapon->GetMouseAimingRate());
		}
		else
		{
			GetBlasterCharacter()->ResetMouseAimingRate();
		}
	}
	if (IsValid(GetBlasterCharacter()) && GetBlasterCharacter()->IsLocallyControlled())
	{
		bIsPressedAiming = bIsAiming;
	}
}

void UCombatComponent::Server_SetIsAiming_Implementation(bool InIsAiming)
{
	bIsAiming = InIsAiming;
	UpdateCharacterSpeed();
}

void UCombatComponent::OnRep_Grenades()
{
	UpdateGrenadesHUD();
}

void UCombatComponent::UpdateGrenadesHUD()
{
	if (IsValid(GetBlasterController()))
	{
		GetBlasterController()->SetHUDGrenadeCount(Grenades);
	}
}

void UCombatComponent::InitializeWeaponCarriedAmmo()
{
	CarriedAmmoAmountMap.Emplace(EWeaponType::EWT_AssaultRifle, StartARAmmoAmount);
	CarriedAmmoAmountMap.Emplace(EWeaponType::EWT_RocketLauncher, StartRocketAmount);
	CarriedAmmoAmountMap.Emplace(EWeaponType::EWT_Pistol, StartPistolAmount);
	CarriedAmmoAmountMap.Emplace(EWeaponType::EWT_SMG, StartSMGAmount);
	CarriedAmmoAmountMap.Emplace(EWeaponType::EWT_Shotgun, StartShotgunAmount);
	CarriedAmmoAmountMap.Emplace(EWeaponType::EWT_SniperRifle, StartSniperRifleAmount);
	CarriedAmmoAmountMap.Emplace(EWeaponType::EWT_GrenadeLauncher, StartGrenadeAmount);
}
