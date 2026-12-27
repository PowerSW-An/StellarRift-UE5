// Fill out your copyright notice in the Description page of Project Settings.


#include "ActorComponent/BuffComponent.h"

#include "Character/BlasterCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

// Sets default values for this component's properties
UBuffComponent::UBuffComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}


// Called when the game starts
void UBuffComponent::BeginPlay()
{
	Super::BeginPlay();
}


// Called every frame
void UBuffComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	HealthRampup(DeltaTime);
	ReplenishShieldRampup(DeltaTime);
}

void UBuffComponent::InitializeSpeed(float InBaseSpeed, float InCrouchSpeed)
{
	InitialBaseSpeed = InBaseSpeed;
	InitialCrouchSpeed = InCrouchSpeed;
}

void UBuffComponent::InitializeJumpZVelocity(float InJumpZVelocity)
{
	InitialJumpZVelocity = InJumpZVelocity;
}

void UBuffComponent::BuffSpeed(float InBaseSpeed, float InCrouchSpeed, float InSpeedTime)
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(GetOwner());
	if (IsValid(Character) && Character->HasAuthority())
	{
		GetWorld()->GetTimerManager().SetTimer(BuffSpeedTimerHandle, this, &UBuffComponent::ResetInitialBaseSpeed,
		                                       InSpeedTime);
		if (IsValid(Character->GetCharacterMovement()))
		{
			Character->SetCharacterMovementSpeed(InBaseSpeed,InCrouchSpeed);
		}
		Multicast_SetMoveSpeed(InBaseSpeed, InCrouchSpeed);
	}
}

void UBuffComponent::BuffJump(float InJumpZVelocity, float InJumpTime)
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(GetOwner());
	if (IsValid(Character) && IsValid(Character->GetCharacterMovement()))
	{
		Character->GetCharacterMovement()->JumpZVelocity = InJumpZVelocity;
		Character->GetWorldTimerManager().SetTimer(BuffJumpTimerHandle,this,&UBuffComponent::ResetInitialJumpZVelocity,InJumpTime);
	}
	Multicast_SetJumpZVelocity(InJumpZVelocity);
}

void UBuffComponent::ResetInitialJumpZVelocity()
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(GetOwner());
	if (IsValid(Character) && IsValid(Character->GetCharacterMovement()))
	{
		Character->GetCharacterMovement()->JumpZVelocity = InitialJumpZVelocity;
	}
	Multicast_SetJumpZVelocity(InitialJumpZVelocity);
}

void UBuffComponent::Multicast_SetJumpZVelocity_Implementation(float InJumpZVelocity)
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(GetOwner());
	if (IsValid(Character) && IsValid(Character->GetCharacterMovement()))
	{
		Character->GetCharacterMovement()->JumpZVelocity = InJumpZVelocity;
	}
}

void UBuffComponent::ResetInitialBaseSpeed()
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(GetOwner());
	if (IsValid(Character) && IsValid(Character->GetCharacterMovement()))
	{
		Character->SetCharacterMovementSpeed(InitialBaseSpeed,InitialCrouchSpeed);
	}
	Multicast_SetMoveSpeed(InitialBaseSpeed, InitialCrouchSpeed);
}

void UBuffComponent::Multicast_SetMoveSpeed_Implementation(float InBaseSpeed, float InCrouchSpeed)
{
	ABlasterCharacter* Character = Cast<ABlasterCharacter>(GetOwner());
	if (IsValid(Character) && IsValid(Character->GetCharacterMovement()))
	{
		Character->SetCharacterMovementSpeed(InBaseSpeed,InCrouchSpeed);
	}
}

void UBuffComponent::Heal(float HealthAmount, float HealthTime)
{
	if (HealthAmount <= 0.f || HealthTime <= 0.f) return;
	bIsHealing = true;
	HealthRate = HealthAmount / HealthTime;
	AmountToHealth += HealthAmount;
}

void UBuffComponent::ReplenishShield(float ShieldAmount, float ShieldTime)
{
	if (ShieldAmount <= 0.f || ShieldTime <= 0.f) return;
	bIsReplenishShielding = true;
	ShieldRate = ShieldAmount / ShieldTime;
	AmountToShield += ShieldAmount;
}

void UBuffComponent::ReplenishShieldRampup(float DeltaTime)
{
	if (!bIsReplenishShielding
		|| !IsValid(BlasterCharacter)
		|| BlasterCharacter->GetIsElim()
		|| !BlasterCharacter->HasAuthority()
		|| AmountToShield <= 0.f)
		return;
	const float ShieldFrame = FMath::Min(ShieldRate * DeltaTime, AmountToShield);
	BlasterCharacter->AddShield(ShieldFrame);
	AmountToShield -= ShieldFrame;
	if (AmountToShield <= 0.f || BlasterCharacter->GetCurrentShield() >= BlasterCharacter->GetMaxShield())
	{
		bIsReplenishShielding = false;
		AmountToShield = 0.f;
	}
}

void UBuffComponent::HealthRampup(float DeltaTime)
{
	if (!bIsHealing
		|| !IsValid(BlasterCharacter)
		|| BlasterCharacter->GetIsElim()
		|| !BlasterCharacter->HasAuthority()
		|| AmountToHealth <= 0.f)
		return;
	const float HealthFrame = FMath::Min(HealthRate * DeltaTime, AmountToHealth);
	BlasterCharacter->AddHealth(HealthFrame);
	AmountToHealth -= HealthFrame;
	if (AmountToHealth <= 0.f || BlasterCharacter->GetCurrentHealth() >= BlasterCharacter->GetMaxHealth())
	{
		bIsHealing = false;
		AmountToHealth = 0.f;
	}
}
