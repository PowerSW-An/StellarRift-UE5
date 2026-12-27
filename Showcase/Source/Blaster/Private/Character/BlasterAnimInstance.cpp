// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/BlasterAnimInstance.h"

#include "ActorComponent/CombatComponent.h"
#include "Character/BlasterCharacter.h"
#include "Engine/SkeletalMeshSocket.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Weapon/WeaponBase.h"

void UBlasterAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	BlasterCharacter = Cast<ABlasterCharacter>(TryGetPawnOwner());
}

void UBlasterAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!IsValid(BlasterCharacter))
	{
		BlasterCharacter = Cast<ABlasterCharacter>(TryGetPawnOwner());
	}
	
	if (!IsValid(BlasterCharacter)) return;
	bLocallyControlled = BlasterCharacter->IsLocallyControlled();
	FVector Velocity = BlasterCharacter->GetVelocity();
	Velocity.Z = 0.f;
	MoveSpeed = Velocity.Size();

	bIsInAiring = BlasterCharacter->GetCharacterMovement()->IsFalling();
	bIsAccelerating = BlasterCharacter->GetCharacterMovement()->GetCurrentAcceleration().Size() > 0.f;
	bEquippedWeapon = BlasterCharacter->IsEquippedWeapon();
	bIsCrouching = BlasterCharacter->bIsCrouched;
	bIsAiming = BlasterCharacter->IsAiming();

	FRotator AnimRotation = BlasterCharacter->GetBaseAimRotation();
	FRotator MovementRotation = UKismetMathLibrary::MakeRotFromX(BlasterCharacter->GetVelocity());
	const FRotator DeltaRot = UKismetMathLibrary::NormalizedDeltaRotator(MovementRotation, AnimRotation);
	OffsetDeltaRotation = FMath::RInterpTo(OffsetDeltaRotation, DeltaRot, DeltaSeconds, 6.f);
	OffsetYaw = OffsetDeltaRotation.Yaw;

	CharacterLastFrameRotation = CharacterRotation;
	CharacterRotation = BlasterCharacter->GetActorRotation();

	const FRotator Delta = UKismetMathLibrary::NormalizedDeltaRotator(CharacterRotation, CharacterLastFrameRotation);
	const float TargetYaw = Delta.Yaw / DeltaSeconds;
	const float Interp = FMath::FInterpTo(Learn, TargetYaw, DeltaSeconds, 6.f);
	Learn = FMath::Clamp(Interp, -90.f, 90.f);


	Aim_Yaw = BlasterCharacter->GetAO_Yaw();
	Aim_Pitch = BlasterCharacter->GetAO_Pitch();

	if (bEquippedWeapon)
	{
		AWeaponBase* Equippedweapon = BlasterCharacter->GetEquippedWeapon();
		if (IsValid(BlasterCharacter->GetMesh()) && IsValid(Equippedweapon) && IsValid(Equippedweapon->GetWeaponMesh()))
		{
			USkeletalMeshComponent* CharMesh = BlasterCharacter->GetMesh();
			USkeletalMeshComponent* WeaponMesh = Equippedweapon->GetWeaponMesh();

			LeftHandTransform = WeaponMesh->GetSocketTransform(FName("LeftHandSocket"), RTS_World);
			FVector OutPosition;
			FRotator OutRotation;
			CharMesh->TransformToBoneSpace(FName("hand_r"), LeftHandTransform.GetLocation(),
			                               FRotator::ZeroRotator, OutPosition, OutRotation);
			LeftHandTransform.SetLocation(OutPosition);
			LeftHandTransform.SetRotation(FQuat(OutRotation));

			// RelCached：hand_r -> 武器的旋转。武器刚性挂在 hand_r 下的 RightHandSocket 上，
			// 同一把武器是常量；换武器时重取一次
			if (CachedGripWeapon.Get() != Equippedweapon)
			{
				const USkeletalMeshSocket* HandSocket = CharMesh->GetSocketByName(FName(TEXT("RightHandSocket")));
				if (HandSocket && HandSocket->BoneName == FName(TEXT("hand_r")))
				{
					CachedHandToWeaponRotation = HandSocket->GetSocketLocalTransform().GetRotation();
				}
				else
				{
					// 兜底：挂接方式不同时，用世界旋转反推一次
					const FQuat HandW = CharMesh->GetSocketTransform(FName(TEXT("hand_r")), RTS_World).GetRotation();
					CachedHandToWeaponRotation = HandW.Inverse() * WeaponMesh->GetComponentQuat();
				}
				CachedGripWeapon = Equippedweapon;
			}

			// 所有端用同一份瞄准旋转算同一个结果：本地=本帧控制旋转，服务器=ServerMove 的旋转，
			// 模拟代理=Actor 朝向 + RemoteViewPitch
			const FRotator AimRotation = BlasterCharacter->GetAimRotation();
			const FVector AimDirection = AimRotation.Vector();
			const FVector AimUp = BlasterCharacter->GetActorUpVector();

			if (!AimDirection.IsNearlyZero())
			{
				const FQuat WantedWeaponWorld = FRotationMatrix::MakeFromXZ(AimDirection, AimUp).ToQuat();
				const FQuat WantedHandWorld = WantedWeaponWorld * CachedHandToWeaponRotation.Inverse();
				RightHandRotation = WantedHandWorld.Rotator();
			}
		}
	}
	bRotateRootBase = BlasterCharacter->ShouldRotateRootBone();
	TurningInPlace = BlasterCharacter->GetTurningInPlace();
	bIsElim = BlasterCharacter->GetIsElim();
	bUseFABRIK = BlasterCharacter->GetCombatState() == ECombatState::ECS_Unoccupied;
	if (IsValid(BlasterCharacter) 
		&& IsValid(BlasterCharacter->GetCombatComponent()) 
		&& BlasterCharacter->IsLocallyControlled()
		&& BlasterCharacter->GetCombatState() != ECombatState::ECS_ThrowingGrenade
		&& BlasterCharacter->bFinishedSwapping)
	{
		bUseFABRIK = !BlasterCharacter->GetCombatComponent()->GetIslocallyReload();
	} 
	bUseAimOffset = BlasterCharacter->GetCombatState() == ECombatState::ECS_Unoccupied && !BlasterCharacter->GetDisableGameplay();
	bUseRightTransform = BlasterCharacter->GetCombatState() == ECombatState::ECS_Unoccupied && !BlasterCharacter->GetDisableGameplay();
	bIsHoldingFlag = BlasterCharacter->GetIsHoldingFlag();

}
