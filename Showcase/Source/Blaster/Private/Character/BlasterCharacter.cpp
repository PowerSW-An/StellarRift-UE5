// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/BlasterCharacter.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ActorComponent/BuffComponent.h"
#include "ActorComponent/CombatComponent.h"
#include "ActorComponent/LagCompensationComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameMode/BlasterGameModeBase.h"
#include "GameState/BlasterGameState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "PlayerController/BlasterPlayerController.h"
#include "PlayerStates/BlasterPlayerState.h"
#include "Weapon/WeaponBase.h"

// Sets default values
ABlasterCharacter::ABlasterCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	CameraSpringArm = CreateDefaultSubobject<USpringArmComponent>(FName("CameraSpringArm"));
	CameraSpringArm->SetupAttachment(GetMesh());
	CameraSpringArm->TargetArmLength = 600.f;
	CameraSpringArm->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraSpringArm, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	OverheadWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("WidgetComponent"));
	OverheadWidget->SetupAttachment(RootComponent);

	CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("CombatComponent"));
	CombatComponent->SetIsReplicated(true);

	BuffComponent = CreateDefaultSubobject<UBuffComponent>(TEXT("BuffComponent"));
	BuffComponent->SetIsReplicated(true);

	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionObjectType(ECC_SkeletalMesh);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetMesh()->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);

	TurningInPlace = ETurningInPlace::NotTurning;
	TurningTime = 10.f;

	SetNetUpdateFrequency(66.f);
	SetMinNetUpdateFrequency(33.f);
	GetCharacterMovement()->RotationRate = FRotator(0.f, 850.f, 0.f);


	DissolveTimeline = CreateDefaultSubobject<UTimelineComponent>(TEXT("DissolveTimeline"));

	GrenadeMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrenadeMesh"));
	GrenadeMeshComp->SetupAttachment(GetMesh(), FName("RightGrenadeSocket"));
	GrenadeMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);


	InitializeServerRewindBoxComponents();
	LagCompensationComponent = CreateDefaultSubobject<ULagCompensationComponent>(TEXT("LagCompensationComponent"));
	
	if (IsValid(GetCharacterMovement()))
	{
		GetCharacterMovement()->MaxStepHeight = 60.f;
	}
}

void ABlasterCharacter::InitializeServerRewindBoxComponents()
{
	HeadBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HeadBox"));
	HeadBox->SetupAttachment(GetMesh(),TEXT("head"));
	HeadBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("head"), HeadBox);

	PelvisBox = CreateDefaultSubobject<UBoxComponent>(TEXT("PelvisBox"));
	PelvisBox->SetupAttachment(GetMesh(),TEXT("pelvis"));
	PelvisBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("pelvis"), PelvisBox);

	Spine_02Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Spine_02Box"));
	Spine_02Box->SetupAttachment(GetMesh(),TEXT("spine_02"));
	Spine_02Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("spine_02"), Spine_02Box);

	Spine_03Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Spine_03Box"));
	Spine_03Box->SetupAttachment(GetMesh(),TEXT("spine_03"));
	Spine_03Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("spine_03"), Spine_03Box);

	BackpackBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BackpackBox"));
	BackpackBox->SetupAttachment(GetMesh(),TEXT("backpack"));
	BackpackBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("backpack"), BackpackBox);

	BlanketBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BlanketBox"));
	BlanketBox->SetupAttachment(GetMesh(),TEXT("backpack"));
	BlanketBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("blanket"), BlanketBox);

	UpperArm_LBox = CreateDefaultSubobject<UBoxComponent>(TEXT("UpperArm_LBox"));
	UpperArm_LBox->SetupAttachment(GetMesh(),TEXT("upperarm_l"));
	UpperArm_LBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("upperarm_l"), UpperArm_LBox);

	LowerArm_LBox = CreateDefaultSubobject<UBoxComponent>(TEXT("LowerArm_LBox"));
	LowerArm_LBox->SetupAttachment(GetMesh(),TEXT("lowerarm_l"));
	LowerArm_LBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("lowerarm_l"), LowerArm_LBox);

	Hand_LBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Hand_LBox"));
	Hand_LBox->SetupAttachment(GetMesh(),TEXT("hand_l"));
	Hand_LBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("hand_l"), Hand_LBox);

	UpperArm_RBox = CreateDefaultSubobject<UBoxComponent>(TEXT("UpperArm_RBox"));
	UpperArm_RBox->SetupAttachment(GetMesh(),TEXT("upperarm_r"));
	UpperArm_RBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("upperarm_r"), UpperArm_RBox);

	LowerArm_RBox = CreateDefaultSubobject<UBoxComponent>(TEXT("LowerArm_RBox"));
	LowerArm_RBox->SetupAttachment(GetMesh(),TEXT("lowerarm_r"));
	LowerArm_RBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("lowerarm_r"), LowerArm_RBox);

	Hand_RBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Hand_RBox"));
	Hand_RBox->SetupAttachment(GetMesh(),TEXT("hand_r"));
	Hand_RBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("hand_r"), Hand_RBox);

	Thigh_LBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Thigh_LBox"));
	Thigh_LBox->SetupAttachment(GetMesh(),TEXT("thigh_l"));
	Thigh_LBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("thigh_l"), Thigh_LBox);

	Calf_LBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Calf_LBox"));
	Calf_LBox->SetupAttachment(GetMesh(),TEXT("calf_l"));
	Calf_LBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("calf_l"), Calf_LBox);

	Foot_LBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Foot_LBox"));
	Foot_LBox->SetupAttachment(GetMesh(),TEXT("foot_l"));
	Foot_LBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("foot_l"), Foot_LBox);

	Thigh_RBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Thigh_RBox"));
	Thigh_RBox->SetupAttachment(GetMesh(),TEXT("thigh_r"));
	Thigh_RBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("thigh_r"), Thigh_RBox);

	Calf_RBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Calf_RBox"));
	Calf_RBox->SetupAttachment(GetMesh(),TEXT("calf_r"));
	Calf_RBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("calf_r"), Calf_RBox);

	Foot_RBox = CreateDefaultSubobject<UBoxComponent>(TEXT("Foot_RBox"));
	Foot_RBox->SetupAttachment(GetMesh(),TEXT("foot_r"));
	Foot_RBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitBoxMap.Add(FName("foot_r"), Foot_RBox);
}


void ABlasterCharacter::StartDissolve()
{
	if (IsValid(DissolveTimeline) && IsValid(DissolveCurve))
	{
		DissolveTrace.BindDynamic(this, &ABlasterCharacter::UpdateDissolveMaterial);
		DissolveTimeline->AddInterpFloat(DissolveCurve, DissolveTrace);
		// DissolveTimelineFinishedEvent.BindUFunction(this,FName("OnDissolveTimelineFinished"));
		// DissolveTimeline->SetTimelineFinishedFunc(DissolveTimelineFinishedEvent);
		DissolveTimeline->PlayFromStart();
	}
}

// void ABlasterCharacter::OnDissolveTimelineFinished()
// {
// 	if (IsValid(GetMesh()))
// 	{
// 		GetMesh()->SetVisibility(false);
// 	}
// }

void ABlasterCharacter::UpdateDissolveMaterial(float Output)
{
	if (IsValid(DissolveMaterialInstanceDynamic))
	{
		DissolveMaterialInstanceDynamic->SetScalarParameterValue(FName("Dissolve"), Output);
	}
}

void ABlasterCharacter::PollInit()
{
	if (!IsValid(BlasterPlayerState))
	{
		BlasterPlayerState = Cast<ABlasterPlayerState>(GetPlayerState());
		if (IsValid(BlasterPlayerState))
		{
			BlasterPlayerState->AddToScore(0.f);
			BlasterPlayerState->AddToDefeat(0.f);
			SetTeamColor(BlasterPlayerState->GetTeamType());
		}
		ABlasterGameState* GameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
		if (IsValid(GameState))
		{
			if (GameState->PlayerStateTopScoreArray.Contains(BlasterPlayerState))
			{
				MulticastGainTheCrown();
			}
		}
	}
}


void ABlasterCharacter::PlayReloadAnimMontage() const
{
	if (IsValid(ReloadMontage) && IsValid(CombatComponent) && IsValid(CombatComponent->EquippedWeapon))
	{
		if (CombatComponent->EquippedWeapon->GetReloadSectionName() != NAME_None)
		{
			UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
			if (IsValid(AnimInstance))
			{
				AnimInstance->Montage_Play(ReloadMontage);
				AnimInstance->Montage_JumpToSection(CombatComponent->EquippedWeapon->GetReloadSectionName());
			}
		}
	}
}

void ABlasterCharacter::PlayThrowingGrenadeAnimMontage() const
{
	if (IsValid(GetAnimInstance()) && IsValid(ThrowingGrenadeMontage))
	{
		GetAnimInstance()->Montage_Play(ThrowingGrenadeMontage);
	}
}

void ABlasterCharacter::PauseThrowingGrenadeAnimMontage() const
{
	if (IsValid(GetAnimInstance()) && IsValid(ThrowingGrenadeMontage))
	{
		GetAnimInstance()->Montage_Pause(ThrowingGrenadeMontage);
	}
}

void ABlasterCharacter::ResumeThrowingGrenadeAnimMontage() const
{
	if (IsValid(GetAnimInstance()) && IsValid(ThrowingGrenadeMontage))
	{
		if (!GetAnimInstance()->Montage_IsPlaying(ThrowingGrenadeMontage))
		{
			GetAnimInstance()->Montage_Resume(ThrowingGrenadeMontage);
		}
	}
}

void ABlasterCharacter::StopReloadAnimMontage() const
{
	if (IsValid(GetAnimInstance()) && IsValid(ReloadMontage))
	{
		if (GetAnimInstance()->Montage_IsActive(ReloadMontage))
		{
			GetAnimInstance()->Montage_Stop(0.2f, ReloadMontage);
		}
	}
}

void ABlasterCharacter::StopThrowingGrenadeAnimMontage() const
{
	if (IsValid(GetAnimInstance()) && IsValid(ThrowingGrenadeMontage))
	{
		if (GetAnimInstance()->Montage_IsActive(ThrowingGrenadeMontage))
		{
			GetAnimInstance()->Montage_Stop(0.2f, ThrowingGrenadeMontage);
		}
	}
}


void ABlasterCharacter::OnReloadButtonPressed()
{
	if (GetIsHoldingFlag()) return;
	if (bDisableGameplay) return;
	if (IsValid(CombatComponent))
	{
		CombatComponent->Reload();
	}
}

void ABlasterCharacter::OnTrowingGrenadePressed()
{
	if (GetIsHoldingFlag()) return;
	bIsTrowingGrenadePressed = true;
	if (IsValid(CombatComponent))
	{
		CombatComponent->ThrowingGrenade();
	}
}

void ABlasterCharacter::OnTrowingGrenadeReleased()
{
	if (GetIsHoldingFlag()) return;
	bIsTrowingGrenadePressed = false;
	if (IsValid(CombatComponent) && CombatComponent->GetIsHostGrenade())
	{
		CombatComponent->SetIsHostGrenade(false);
		ResumeThrowingGrenadeAnimMontage();
	}
}

void ABlasterCharacter::AddHealth(float HealAmount)
{
	CurrentHealth = FMath::Clamp(CurrentHealth + HealAmount, 0.f, MaxHealth);
	UpdateHealthHUD();
}

void ABlasterCharacter::AddShield(float ShieldAmount)
{
	CurrentShield = FMath::Clamp(CurrentShield + ShieldAmount, 0.f, MaxShield);
	UpdateShieldHUD();
}

void ABlasterCharacter::SetCharacterMovementSpeed(float InBaseSpeed, float InCrouchSpeed)
{
	if (IsValid(GetCharacterMovement()))
	{
		GetCharacterMovement()->MaxWalkSpeed = InBaseSpeed;
		GetCharacterMovement()->MaxWalkSpeedCrouched = InCrouchSpeed;

		if (IsValid(CombatComponent))
		{
			CombatComponent->InitializeSpeed(InBaseSpeed, InCrouchSpeed);
		}
	}
}

void ABlasterCharacter::SetTeamColor(const ETeamType& InType)
{
	if (!IsValid(GetMesh()) || !IsValid(BlueMatInstance) || !IsValid(RedMatInstance) || !IsValid(DissolveRedMatInstance)
		|| !IsValid(
			DissolveBlueMatInstance))
		return;
	if (InType == ETeamType::ET_Blue || InType == ETeamType::ET_None)
	{
		DissolvedMaterialInstance = DissolveBlueMatInstance;
		GetMesh()->SetMaterial(0, BlueMatInstance);
	}
	else if (InType == ETeamType::ET_Red)
	{
		DissolvedMaterialInstance = DissolveRedMatInstance;
		GetMesh()->SetMaterial(0, RedMatInstance);
	}
}

AWeaponBase* ABlasterCharacter::GetTheFlag() const
{
	if (IsValid(CombatComponent))
	{
		return CombatComponent->TheFlag;
	}
	return nullptr;
}

FRotator ABlasterCharacter::GetAimRotation() const
{
	// 本地：本帧 ControlRotation；服务器上该玩家的 pawn：ServerMove 写入的 ControlRotation
	if (GetController() != nullptr)
	{
		return GetController()->GetControlRotation();
	}
	// 客户端上的模拟代理：ActorRotation（yaw）+ 复制的 RemoteViewPitch（pitch）
	return GetBaseAimRotation();
}

// Called when the game starts or when spawned
void ABlasterCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		OnTakeAnyDamage.AddDynamic(this, &ABlasterCharacter::ReceiveDamage);
		SpawnDefaultWeapon();
		UpdateWeaponAmmoHUD();
	}
	if (IsValid(GrenadeMeshComp))
	{
		GrenadeMeshComp->SetVisibility(false);
	}
}

void ABlasterCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	RotateInPlace(DeltaTime);


	if (IsLocallyControlled())
	{
		HideCameraIfCharacterClose();
		// InitializeHealthHUD();
	}
	PollInit();
}

void ABlasterCharacter::RotateInPlace(float DeltaTime)
{
	if (GetIsHoldingFlag())
	{
		GetCharacterMovement()->bUseControllerDesiredRotation = true;
		bUseControllerRotationYaw = false;
		TurningInPlace = ETurningInPlace::NotTurning;
		return;
	}
	if (IsValid(CombatComponent) && IsValid(CombatComponent->EquippedWeapon))
	{
		GetCharacterMovement()->bUseControllerDesiredRotation = false;
		bUseControllerRotationYaw = true;
	}
	if (bDisableGameplay)
	{
		bUseControllerRotationYaw = false;
		TurningInPlace = ETurningInPlace::NotTurning;
		return;
	}
	if (GetLocalRole() > ROLE_SimulatedProxy && IsLocallyControlled())
	{
		UpdateAimOffset(DeltaTime);
	}
	else
	{
		TimeSinceLastMovementReplication += DeltaTime;
		if (TimeSinceLastMovementReplication > 0.25f)
		{
			OnRep_ReplicatedMovement();
		}
		CalculateAO_Pitch();
	}
}

void ABlasterCharacter::UpdateAimOffset(float DeltaTime)
{
	if (!IsValid(CombatComponent) || !IsValid(CombatComponent->EquippedWeapon)) return;

	float MovementSpeed = CalculateSpeed();
	bool IsInAir = GetCharacterMovement()->IsFalling();
	bUseControllerRotationYaw = true;

	FRotator BaseRotation = GetBaseAimRotation();
	if (MovementSpeed == 0.f && !IsInAir)
	{
		bRotateRootBase = true;
		FRotator CurrentAimRotation = FRotator(0.f, BaseRotation.Yaw, 0.f);
		FRotator DeltaAimRotation = UKismetMathLibrary::NormalizedDeltaRotator(CurrentAimRotation, StartAimRotation);
		AO_Yaw = DeltaAimRotation.Yaw;
		if (TurningInPlace == ETurningInPlace::NotTurning)
		{
			InterpAO_Yaw = AO_Yaw;
		}
		UpdateTurningInPlace(DeltaTime);
	}
	if (MovementSpeed > 0.f || IsInAir)
	{
		bRotateRootBase = false;
		StartAimRotation = FRotator(0.f, BaseRotation.Yaw, 0.f);
		AO_Yaw = 0.f;
		TurningInPlace = ETurningInPlace::NotTurning;
	}

	//// 将整个 FRotator 的所有轴（Pitch/Yaw/Roll）自动拉回 -180 ~ 180 的标准范围 网络传输不会有负数，会导致-30变330
	CalculateAO_Pitch();
}

void ABlasterCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
}

void ABlasterCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
}

void ABlasterCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (IsValid(DefaultMappingContext))
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* InputSystem = ULocalPlayer::GetSubsystem<
				UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				InputSystem->AddMappingContext(DefaultMappingContext, 1);
			}
		}
	}
}

void ABlasterCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();


	if (IsValid(CombatComponent))
	{
		CombatComponent->Character = this;
		if (IsValid(GetCharacterMovement()))
		{
			CombatComponent->InitializeSpeed(GetCharacterMovement()->MaxWalkSpeed,
			                                 GetCharacterMovement()->MaxWalkSpeedCrouched);
		}
	}
	if (IsValid(BuffComponent))
	{
		BuffComponent->BlasterCharacter = this;
		if (IsValid(GetCharacterMovement()))
		{
			BuffComponent->InitializeSpeed(GetCharacterMovement()->MaxWalkSpeed,
			                               GetCharacterMovement()->MaxWalkSpeedCrouched);
			BuffComponent->InitializeJumpZVelocity(GetCharacterMovement()->JumpZVelocity);
		}
	}
	if (IsValid(LagCompensationComponent))
	{
		LagCompensationComponent->Character = this;
		if (IsValid(Controller))
		{
			LagCompensationComponent->PlayerController = Cast<ABlasterPlayerController>(Controller);
		}
	}
}

void ABlasterCharacter::Destroyed()
{
	Super::Destroyed();
	if (IsValid(ElimBotComponent))
	{
		ElimBotComponent->DestroyComponent();
	}

	ABlasterGameModeBase* GameMode = Cast<ABlasterGameModeBase>(UGameplayStatics::GetGameMode(this));
	if (IsValid(GameMode))
	{
		if (IsValid(CombatComponent))
		{
			if (GameMode->GetMatchState() == MatchState::InProgress)
			{
				DestroyOrDropWeapons();
			}
			else
			{
				AWeaponBase* PrimaryWeapon = CombatComponent->EquippedWeapon;
				CombatComponent->EquippedWeapon = nullptr;
				if (IsValid(PrimaryWeapon) && PrimaryWeapon->GetOwner() == this)
				{
					PrimaryWeapon->Destroy();
				}
			}
		}
	}
}

void ABlasterCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	UpdateShieldHUD();
	UpdateHealthHUD();
	UpdateWeaponAmmoHUD();
}


// Called to bind functionality to input
void ABlasterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (IsValid(MoveAction))
		{
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABlasterCharacter::OnMove);
		}

		if (IsValid(LookAction))
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ABlasterCharacter::OnLook);
		}

		if (IsValid(JumpAction))
		{
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ABlasterCharacter::Jump);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this,
			                                   &ABlasterCharacter::StopJumping);
		}

		if (IsValid(EquippedAction))
		{
			EnhancedInputComponent->BindAction(EquippedAction, ETriggerEvent::Started, this,
			                                   &ABlasterCharacter::OnEquip);
		}

		if (CrouchAction)
		{
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this,
			                                   &ABlasterCharacter::OnCrouchButtonPressed);
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Completed, this,
			                                   &ABlasterCharacter::OnUnCrouchButtonReleased);
		}

		if (AimAction)
		{
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this,
			                                   &ABlasterCharacter::OnAimButtonPressed);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this,
			                                   &ABlasterCharacter::OnAimButtonReleased);
		}

		if (FireAction)
		{
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this,
			                                   &ABlasterCharacter::OnFireButtonPressed);
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this,
			                                   &ABlasterCharacter::OnFireButtonReleased);
		}

		if (ReloadAction)
		{
			EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this,
			                                   &ABlasterCharacter::OnReloadButtonPressed);
		}

		if (IsValid(ThrowingGrenadeAction))
		{
			EnhancedInputComponent->BindAction(ThrowingGrenadeAction, ETriggerEvent::Started, this,
			                                   &ABlasterCharacter::OnTrowingGrenadePressed);
			EnhancedInputComponent->BindAction(ThrowingGrenadeAction, ETriggerEvent::Completed, this,
			                                   &ABlasterCharacter::OnTrowingGrenadeReleased);
		}
	}
}

void ABlasterCharacter::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ABlasterCharacter, OverlappingWeapon, COND_OwnerOnly);
	DOREPLIFETIME(ABlasterCharacter, CurrentHealth);
	DOREPLIFETIME(ABlasterCharacter, bDisableGameplay);
	DOREPLIFETIME(ABlasterCharacter, CurrentShield);
}

void ABlasterCharacter::SetOverlappingWeapon(AWeaponBase* InWeapon)
{
	if (HasAuthority())
	{
		if (IsLocallyControlled())
		{
			if (IsValid(InWeapon))
			{
				InWeapon->ShowPickupWidget(true);
			}
			else
			{
				if (IsValid(OverlappingWeapon))
				{
					OverlappingWeapon->ShowPickupWidget(false);
				}
			}
		}
		OverlappingWeapon = InWeapon;
	}
}

bool ABlasterCharacter::IsEquippedWeapon() const
{
	return IsValid(CombatComponent) && IsValid(CombatComponent->EquippedWeapon);
}

bool ABlasterCharacter::IsAiming() const
{
	return IsValid(CombatComponent) && CombatComponent->bIsAiming;
}

void ABlasterCharacter::Jump()
{
	if (GetIsHoldingFlag()) return;
	if (bDisableGameplay) return;
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Super::Jump();
	}
}


void ABlasterCharacter::OnLook(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	if (Controller != nullptr)
	{
		AddControllerYawInput(LookAxisVector.X * MouseAimingRate);
		AddControllerPitchInput(LookAxisVector.Y * MouseAimingRate);
	}
}

void ABlasterCharacter::OnMove(const FInputActionValue& Value)
{
	if (bDisableGameplay) return;
	FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, MovementVector.Y);
		AddMovementInput(RightDirection, MovementVector.X);
	}
}

void ABlasterCharacter::OnEquip()
{
	if (GetIsHoldingFlag()) return;
	if (bDisableGameplay) return;
	if (!IsValid(CombatComponent)) return;
	Server_EquipButtonPressed();
	bool bSwap = CombatComponent->ShouldSwapWeapon() && !HasAuthority() && !HasAuthority() && OverlappingWeapon ==
		nullptr;
	if (bSwap)
	{
		CombatComponent->StopMontageAnim(CombatComponent->CombatState);
		PlaySwapWeaponAnimMontage();
		CombatComponent->CombatState = ECombatState::ECS_SwappingWeapons;
		bFinishedSwapping = false;
	}
}


void ABlasterCharacter::Server_EquipButtonPressed_Implementation()
{
	if (IsValid(CombatComponent))
	{
		if (IsValid(OverlappingWeapon))
		{
			CombatComponent->EquipWeapon(OverlappingWeapon);
		}
		else
		{
			if (CombatComponent->ShouldSwapWeapon())
			{
				CombatComponent->SwapWeapon();
			}
		}
	}
}


void ABlasterCharacter::OnCrouchButtonPressed()
{
	if (GetIsHoldingFlag()) return;
	if (bDisableGameplay) return;
	Crouch();
}

void ABlasterCharacter::OnUnCrouchButtonReleased()
{
	if (GetIsHoldingFlag()) return;
	UnCrouch();
}

void ABlasterCharacter::OnAimButtonPressed()
{
	if (GetIsHoldingFlag()) return;
	if (bDisableGameplay) return;
	if (IsValid(CombatComponent))
	{
		CombatComponent->SetIsAiming(true);
	}
}

void ABlasterCharacter::OnAimButtonReleased()
{
	if (GetIsHoldingFlag()) return;
	if (IsValid(CombatComponent))
	{
		CombatComponent->SetIsAiming(false);
	}
}

void ABlasterCharacter::OnFireButtonPressed()
{
	if (GetIsHoldingFlag()) return;
	if (bDisableGameplay) return;
	if (IsValid(CombatComponent))
	{
		CombatComponent->FireButtonPressed(true);
	}
}

void ABlasterCharacter::OnFireButtonReleased()
{
	if (GetIsHoldingFlag()) return;
	if (IsValid(CombatComponent))
	{
		CombatComponent->FireButtonPressed(false);
	}
}


void ABlasterCharacter::UpdateTurningInPlace(float DeltaTime)
{
	if (AO_Yaw > 60.f)
	{
		TurningInPlace = ETurningInPlace::TurningRight;
	}
	else if (AO_Yaw < -60.f)
	{
		TurningInPlace = ETurningInPlace::TurningLeft;
	}
	if (TurningInPlace != ETurningInPlace::NotTurning)
	{
		InterpAO_Yaw = FMath::FInterpTo(InterpAO_Yaw, 0.f, DeltaTime, TurningTime);
		AO_Yaw = InterpAO_Yaw;
		if (FMath::Abs(InterpAO_Yaw) < 15.f)
		{
			TurningInPlace = ETurningInPlace::NotTurning;
			StartAimRotation = FRotator(0.f, GetBaseAimRotation().Yaw, 0.f);
		}
	}
}


UAnimInstance* ABlasterCharacter::GetAnimInstance() const
{
	if (IsValid(GetMesh()))
	{
		return GetMesh()->GetAnimInstance();
	}
	return nullptr;
}

bool ABlasterCharacter::GetIsHoldingFlag() const
{
	if (IsValid(CombatComponent))
	{
		return CombatComponent->bIsHoldingFlag;
	}
	return false;
}

void ABlasterCharacter::SetIsHoldingFlag(bool bIsHoldingFlag) const
{
	if (IsValid(CombatComponent))
	{
		CombatComponent->bIsHoldingFlag = bIsHoldingFlag;
	}
}

ETeamType ABlasterCharacter::GetTeamType()
{
	BlasterPlayerState = BlasterPlayerState == nullptr
		                     ? Cast<ABlasterPlayerState>(GetPlayerState())
		                     : BlasterPlayerState;
	if (IsValid(BlasterPlayerState))
	{
		return BlasterPlayerState->GetTeamType();
	}
	return ETeamType::ET_None;
}

void ABlasterCharacter::MulticastGainTheCrown_Implementation()
{
	if (!IsValid(CrownSystem)) return;
	if (!IsValid(CrownSystemComponent))
	{
		CrownSystemComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
			CrownSystem, GetMesh(), FName(), GetActorLocation() + FVector(0.f, 0.f, 110.f),
			GetActorRotation(), EAttachLocation::KeepWorldPosition, false);
	}
	if (IsValid(CrownSystemComponent))
	{
		CrownSystemComponent->Activate();
	}
}

void ABlasterCharacter::MulticastLoseTheCrown_Implementation()
{
	if (IsValid(CrownSystemComponent))
	{
		CrownSystemComponent->DestroyComponent();
	}
}

void ABlasterCharacter::Server_LeftGame_Implementation()
{
	if (IsValid(GetBlasterPlayerController()))
	{
		if (ABlasterPlayerState* BlasterPlayerGameState = GetBlasterPlayerController()->GetPlayerState<
			ABlasterPlayerState>())
		{
			ABlasterGameModeBase* GameModeBase = Cast<ABlasterGameModeBase>(GetWorld()->GetAuthGameMode());
			if (IsValid(GameModeBase))
			{
				GameModeBase->PlayLeftGame(BlasterPlayerGameState);
			}
		}
	}
}


void ABlasterCharacter::OnRep_ReplicatedMovement()
{
	Super::OnRep_ReplicatedMovement();
	SimProxiesTurn();
	TimeSinceLastMovementReplication = 0.f;
}

void ABlasterCharacter::SetMouseAimingRate(float InRate)
{
	MouseAimingRate = InRate;
}

void ABlasterCharacter::ResetMouseAimingRate()
{
	MouseAimingRate = 1.f;
}

void ABlasterCharacter::Elim(bool bLeftGame)
{
	// 监听主机的本地淘汰表现需要先读取当前武器，才能正确关闭狙击镜。
	MulticastElim(bLeftGame);
	DestroyOrDropWeapons();
}

void ABlasterCharacter::MulticastElim_Implementation(bool bLeftGame)
{
	bIsLeftGame = bLeftGame;
	bIsElim = true;
	if (IsLocallyControlled())
	{
		if (IsValid(GetEquippedWeapon()) && GetEquippedWeapon()->GetWeaponType() == EWeaponType::EWT_SniperRifle && IsAiming())
		{
			ShowSniperScopeWidget(false);
		}
		ResetMouseAimingRate();
	}
	PlayElimAnimMontage();
	if (IsValid(GetBlasterPlayerController()))
	{
		GetBlasterPlayerController()->SetHUDWeaponAmmo(0);
		GetBlasterPlayerController()->SetHUDCarriedAmmo(0);
	}
	if (IsValid(DissolvedMaterialInstance))
	{
		DissolveMaterialInstanceDynamic = UMaterialInstanceDynamic::Create(DissolvedMaterialInstance, this);
		if (IsValid(DissolveMaterialInstanceDynamic))
		{
			GetMesh()->SetMaterial(0, DissolveMaterialInstanceDynamic);
			DissolveMaterialInstanceDynamic->SetScalarParameterValue(FName("Dissolve"), 0.55f);
			DissolveMaterialInstanceDynamic->SetScalarParameterValue(FName("Glow"), 200.f);
			StartDissolve();
		}
	}
	bDisableGameplay = true;
	if (IsValid(CombatComponent) && IsLocallyControlled() && CombatComponent->bIsAiming)
	{
		CombatComponent->FireButtonPressed(false);
		CombatComponent->SetIsAiming(false);
	}
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	if (BlasterPlayerController)
	{
		DisableInput(BlasterPlayerController);
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (IsValid(ElimBot))
	{
		FVector ElimBotLocation(GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z + 200.f);
		ElimBotComponent = UGameplayStatics::SpawnEmitterAtLocation(this, ElimBot, ElimBotLocation, GetActorRotation());
	}

	if (IsValid(ElimBotSound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, ElimBotSound, GetActorLocation());
	}
	if (IsValid(CrownSystemComponent))
	{
		CrownSystemComponent->DestroyComponent();
	}
	GetWorldTimerManager().SetTimer(RequestDelayTimerHandle, this, &ABlasterCharacter::RequestDelayFinish,
	                                RequestDelayTime);
}

void ABlasterCharacter::RequestDelayFinish()
{
	ABlasterGameModeBase* GameMode = GetWorld()->GetAuthGameMode<ABlasterGameModeBase>();
	if (IsValid(GameMode) && !bIsLeftGame)
	{
		GameMode->RequestRespawn(this, GetController());
	}
	if (bIsLeftGame && IsLocallyControlled())
	{
		OnLeftGame.Broadcast();
	}
}

void ABlasterCharacter::DestroyOrDropWeapon(AWeaponBase* InWeapon)
{
	if (!IsValid(InWeapon) || InWeapon->GetOwner() != this) return;
	if (InWeapon->bIsDestroyed)
	{
		InWeapon->Destroy();
	}
	else
	{
		InWeapon->Dropped();
	}
}

void ABlasterCharacter::DestroyOrDropWeapons()
{
	if (!HasAuthority() || !IsValid(CombatComponent)) return;

	// 淘汰和旧 Pawn 销毁均可能进入此处。先清槽，避免重复施加冲量或影响新持有者。
	AWeaponBase* PrimaryWeapon = CombatComponent->EquippedWeapon;
	AWeaponBase* SecondWeapon = CombatComponent->SecondaryWeapon;
	AWeaponBase* HeldFlag = CombatComponent->TheFlag;
	CombatComponent->EquippedWeapon = nullptr;
	CombatComponent->SecondaryWeapon = nullptr;
	CombatComponent->TheFlag = nullptr;
	CombatComponent->bIsHoldingFlag = false;

	DestroyOrDropWeapon(PrimaryWeapon);
	DestroyOrDropWeapon(SecondWeapon);
	if (IsValid(HeldFlag) && HeldFlag->GetOwner() == this)
	{
		HeldFlag->Dropped();
	}
}

ECombatState ABlasterCharacter::GetCombatState() const
{
	if (IsValid(CombatComponent))
	{
		return CombatComponent->CombatState;
	}
	return ECombatState::ECS_MAX;
}


void ABlasterCharacter::SimProxiesTurn()
{
	if (!IsValid(CombatComponent) && !IsValid(CombatComponent->EquippedWeapon)) return;
	bRotateRootBase = false;
	float Speed = CalculateSpeed();
	if (Speed > 0.f)
	{
		TurningInPlace = ETurningInPlace::NotTurning;
		return;
	}

	ProxyRotationLastFrame = ProxyRotation;
	ProxyRotation = GetActorRotation();
	ProxyYaw = UKismetMathLibrary::NormalizedDeltaRotator(ProxyRotation, ProxyRotationLastFrame).Yaw;
	if (FMath::Abs(ProxyYaw) > TurnThreshold)
	{
		if (ProxyYaw > TurnThreshold)
		{
			TurningInPlace = ETurningInPlace::TurningRight;
		}
		else if (ProxyYaw < -TurnThreshold)
		{
			TurningInPlace = ETurningInPlace::TurningLeft;
		}
		else
		{
			TurningInPlace = ETurningInPlace::NotTurning;
		}
		return;
	}
	TurningInPlace = ETurningInPlace::NotTurning;
}

void ABlasterCharacter::CalculateAO_Pitch()
{
	AO_Pitch = GetAimRotation().GetNormalized().Pitch;
}

float ABlasterCharacter::CalculateSpeed()
{
	FVector Velocity = GetVelocity();
	Velocity.Z = 0.f;
	return Velocity.Size();
}

void ABlasterCharacter::ReceiveDamage(AActor* DamagedActor, float Damage, const class UDamageType* DamageType,
                                      AController* InstigatedBy, AActor* DamageCauser)
{
	ABlasterGameModeBase* GameMode = GetWorld()->GetAuthGameMode<ABlasterGameModeBase>();
	if (!IsValid(GameMode)) return;
	Damage = GameMode->CalculateDamage(Cast<ABlasterCharacter>(DamageCauser), Cast<ABlasterCharacter>(DamagedActor),
	                                   Damage);
	if (Damage <= 0.f) return;
	float DamageToHealth = Damage;
	if (CurrentShield > 0.f)
	{
		if (CurrentShield >= Damage)
		{
			CurrentShield = FMath::Clamp(CurrentShield - Damage, 0.f, MaxShield);
			DamageToHealth = 0.f;
		}
		else
		{
			DamageToHealth = FMath::Clamp(Damage - CurrentShield, 0.f, Damage);
			CurrentShield = 0.f;
		}
	}
	CurrentHealth = FMath::Clamp(CurrentHealth - DamageToHealth, 0, MaxHealth);
	UpdateHealthHUD();
	UpdateShieldHUD();
	PlayHitReactAnimMontage();

	// bIsElim 用来防止同一帧内多发子弹连续致死时重复结算（重复加分/重复加死亡数/重复重生）
	if (CurrentHealth <= 0.f && !bIsElim)
	{
		if (IsValid(GameMode))
		{
			BlasterPlayerController = IsValid(BlasterPlayerController)
				                          ? BlasterPlayerController
				                          : Cast<ABlasterPlayerController>(GetController());
			if (IsValid(BlasterPlayerController))
			{
				// 攻击者允许为空（环境伤害/击杀者已断开），死亡照常处理
				ABlasterPlayerController* AttackCtr = Cast<ABlasterPlayerController>(InstigatedBy);
				GameMode->PlayerEliminated(this, BlasterPlayerController, AttackCtr);
			}
		}
	}
}

void ABlasterCharacter::SpawnDefaultWeapon()
{
	ABlasterGameModeBase* BlasterGameMode = Cast<ABlasterGameModeBase>(UGameplayStatics::GetGameMode(this));
	if (IsValid(BlasterGameMode) && GetWorld() && IsValid(DefaultWeaponClass) && IsValid(CombatComponent))
	{
		AWeaponBase* DefaultWeapon = GetWorld()->SpawnActor<AWeaponBase>(DefaultWeaponClass);
		if (IsValid(DefaultWeapon))
		{
			DefaultWeapon->bIsDestroyed = true;
			CombatComponent->EquipWeapon(DefaultWeapon);
		}
	}
}


void ABlasterCharacter::HideCameraIfCharacterClose()
{
	if (!IsLocallyControlled()) return;
	if ((FollowCamera->GetComponentLocation() - GetActorLocation()).Size() < CameraThreshold)
	{
		GetMesh()->SetVisibility(false);
		HideOrShowEquippedWeapon(GetEquippedWeapon(), true);
		HideOrShowEquippedWeapon(GetSecondaryWeapon(), true);
	}
	else
	{
		GetMesh()->SetVisibility(true);
		HideOrShowEquippedWeapon(GetEquippedWeapon(), false);
		HideOrShowEquippedWeapon(GetSecondaryWeapon(), false);
	}
}

void ABlasterCharacter::HideOrShowEquippedWeapon(AWeaponBase* InWeapon, bool IsShow)
{
	if (IsValid(InWeapon) && IsValid(InWeapon->GetWeaponMesh()))
	{
		InWeapon->GetWeaponMesh()->bOwnerNoSee = IsShow;
	}
}


void ABlasterCharacter::PlayHitReactAnimMontage() const
{
	if (!IsValid(CombatComponent) || !IsValid(GetEquippedWeapon())) return;
	if (!IsValid(HitReactAnimMontage)) return;
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Play(HitReactAnimMontage);
		const FName SectionName = FName("HitLeft");
		AnimInstance->Montage_JumpToSection(SectionName);
	}
}

void ABlasterCharacter::PlaySwapWeaponAnimMontage() const
{
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Play(SwapMontage);
	}
}

void ABlasterCharacter::PlayFireAnimMontage(bool bIsAiming) const
{
	if (!IsValid(CombatComponent) || !IsValid(GetEquippedWeapon())) return;
	if (!IsValid(FireAnimMontage)) return;

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		const FName SectionName = bIsAiming ? FName("RifleAim") : FName("RifleHip");
		AnimInstance->Montage_Play(FireAnimMontage);
		AnimInstance->Montage_JumpToSection(SectionName);
	}
}

void ABlasterCharacter::PlayElimAnimMontage() const
{
	if (IsValid(ElimMontage))
	{
		UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		if (IsValid(AnimInstance))
		{
			AnimInstance->Montage_Play(ElimMontage);
		}
	}
}

UCameraComponent* ABlasterCharacter::GetFollowCamera() const
{
	return FollowCamera;
}

void ABlasterCharacter::Multicast_PlayHitReactAnimMontage_Implementation() const
{
	PlayHitReactAnimMontage();
}


ABlasterPlayerController* ABlasterCharacter::GetBlasterPlayerController()
{
	if (!IsValid(BlasterPlayerController))
	{
		BlasterPlayerController = Cast<ABlasterPlayerController>(GetController());
	}
	return BlasterPlayerController;
}

ABlasterHUD* ABlasterCharacter::GetBlasterHUD()
{
	if (IsValid(GetBlasterPlayerController()))
	{
		return GetBlasterPlayerController()->GetBlasterHUD();
	}
	return nullptr;
}


AWeaponBase* ABlasterCharacter::GetEquippedWeapon() const
{
	if (IsValid(CombatComponent))
	{
		return CombatComponent->EquippedWeapon;
	}
	return nullptr;
}

AWeaponBase* ABlasterCharacter::GetSecondaryWeapon() const
{
	if (IsValid(CombatComponent))
	{
		return CombatComponent->SecondaryWeapon;
	}
	return nullptr;
}

FHitResult ABlasterCharacter::GetCombatHitResult() const
{
	if (IsValid(CombatComponent))
	{
		return CombatComponent->HitTarget;
	}
	return FHitResult();
}


void ABlasterCharacter::OnRep_OverlappingWeapon(AWeaponBase* OldWeaponBase)
{
	if (IsValid(OverlappingWeapon))
	{
		OverlappingWeapon->ShowPickupWidget(true);
	}
	else
	{
		if (IsValid(OldWeaponBase))
		{
			OldWeaponBase->ShowPickupWidget(false);
		}
	}
}

void ABlasterCharacter::OnRep_CurrentHealth(float LastHealth)
{
	UpdateHealthHUD();
	if (CurrentHealth < LastHealth)
	{
		PlayHitReactAnimMontage();
	}
}

void ABlasterCharacter::OnRep_CurrentShield(float LastShield)
{
	UpdateShieldHUD();
	if (CurrentShield < LastShield)
	{
		PlayHitReactAnimMontage();
	}
}

bool ABlasterCharacter::UpdateHealthHUD()
{
	BlasterPlayerController = Cast<ABlasterPlayerController>(GetController());
	if (IsValid(BlasterPlayerController))
	{
		return BlasterPlayerController->SetHUDHealth(CurrentHealth, MaxHealth);
	}
	return false;
}

void ABlasterCharacter::UpdateWeaponAmmoHUD()
{
	if (IsValid(CombatComponent) && IsValid(CombatComponent->EquippedWeapon))
	{
		if (IsValid(GetBlasterPlayerController()))
		{
			GetBlasterPlayerController()->SetHUDCarriedAmmo(CombatComponent->CarriedAmmoAmount);
			GetBlasterPlayerController()->SetHUDWeaponAmmo(CombatComponent->EquippedWeapon->GetAmmoAmount());
		}
	}
}


void ABlasterCharacter::UpdateShieldHUD()
{
	if (IsValid(GetBlasterPlayerController()))
	{
		GetBlasterPlayerController()->SetHUDShield(CurrentShield, MaxShield);
	}
}
