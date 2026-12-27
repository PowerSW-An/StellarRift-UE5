// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Blaster/BlasterType.h"
#include "BlasterAnimInstance.generated.h"

class ABlasterCharacter;
class AWeaponBase;
/**
 * 
 */
UCLASS()
class BLASTER_API UBlasterAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
	
public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	
private:
	UPROPERTY(BlueprintReadOnly,Category="Character",meta=(AllowPrivateAccess = true))
	TObjectPtr<ABlasterCharacter> BlasterCharacter;
	
	UPROPERTY(BlueprintReadOnly,Category="Move", meta=(AllowPrivateAccess = true))
	float MoveSpeed;
	
	UPROPERTY(BlueprintReadOnly,Category="Move", meta=(AllowPrivateAccess = true))
	bool bIsInAiring;
	
	//加速度
	UPROPERTY(BlueprintReadOnly,Category="Move", meta=(AllowPrivateAccess = true))
	bool bIsAccelerating;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat", meta=(AllowPrivateAccess = true))
	bool bEquippedWeapon;
	
	UPROPERTY(BlueprintReadOnly,Category="Move",meta=(AllowPrivateAccess = true))
	bool bIsCrouching;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat",meta=(AllowPrivateAccess = true))
	bool bIsAiming;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat",meta=(AllowPrivateAccess = true))
	float OffsetYaw;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat",meta=(AllowPrivateAccess = true))
	float Learn;
	
	UPROPERTY(BlueprintReadOnly,Category="Move",meta=(AllowPrivateAccess = true))
	float Aim_Yaw;
	
	UPROPERTY(BlueprintReadOnly,Category="Move",meta=(AllowPrivateAccess=true))
	float Aim_Pitch;
	
	UPROPERTY(BlueprintReadOnly,Category="Weapon",meta=(AllowPrivateAccess = true))
	FTransform LeftHandTransform;
	
	UPROPERTY(BlueprintReadOnly,Category="Move",meta=(AllowPrivateAccess=true))
	ETurningInPlace TurningInPlace;
	
	UPROPERTY(BlueprintReadOnly,Category="Fire", meta=(AllowPrivateAccess = true))
	FRotator RightHandRotation;
	
	UPROPERTY(BlueprintReadOnly,Category="Fire",meta=(AllowPrivateAccess=true))
	bool bLocallyControlled;
	
	UPROPERTY(BlueprintReadOnly,Category="Move",meta=(AllowPrivateAccess=true))
	bool bRotateRootBase;
	
	UPROPERTY(BlueprintReadOnly,Category="Elim",meta=(AllowPrivateAccess=true))
	bool bIsElim;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat",meta=(AllowPrivateAccess=true))
	bool bUseFABRIK;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat",meta=(AllowPrivateAccess=true))
	bool bUseAimOffset;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat",meta=(AllowPrivateAccess=true))
	bool bUseRightTransform;
	
	UPROPERTY(BlueprintReadOnly,Category="Combat",meta=(AllowPrivateAccess=true))
	bool bIsHoldingFlag;
	
	FRotator OffsetDeltaRotation;
	FRotator CharacterLastFrameRotation;
	FRotator CharacterRotation;
	
	
	/** hand_r 骨骼空间 -> 武器的相对旋转（Rel 的缓存）。武器挂在 RightHandSocket 上，同一把武器是常量 */
	FQuat CachedHandToWeaponRotation = FQuat::Identity;

	/** 已经缓存 CachedHandToWeaponRotation 的武器；换武器时失效 */
	TWeakObjectPtr<AWeaponBase> CachedGripWeapon;
	
	
};
