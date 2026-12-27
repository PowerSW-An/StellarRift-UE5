// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "LagCompensationComponent.h"
#include "Blaster/BlasterType.h"
#include "Components/ActorComponent.h"
#include "CombatComponent.generated.h"

namespace SRCaptureAim
{
	/** Capture-only: explicit muzzle ray for the next FireButtonPressed on the local host. */
	BLASTER_API void Set(const FVector& Start, const FVector& Target);
	BLASTER_API void Clear();
}

class AFlag;
class AProjectileActor;
class ABlasterHUD;
class ABlasterPlayerController;
class AWeaponBase;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class BLASTER_API UCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	friend class ABlasterCharacter;
	UCombatComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;

	void EquipWeapon(AWeaponBase* WeaponToEquip);
	void EquipPrimaryWeapon(AWeaponBase* InWeapon);
	void EquipSecondaryWeapon(AWeaponBase* InWeaponBase);

	void SetIsAiming(bool InIsAiming);

	UFUNCTION(Server, Reliable)
	void Server_SetIsAiming(bool InIsAiming);

	void FireButtonPressed(bool bPressed);

	void Reload();


	UFUNCTION(BlueprintCallable)
	void FinishReload();

	UFUNCTION(BlueprintCallable)
	void FinishShotgunReload();


	void JumpShotgunReloadEnd();
	void ThrowingGrenade();

	UFUNCTION(Server, Reliable)
	void Server_ThrowingGrenade();

	UFUNCTION(BlueprintCallable)
	void TrowingGrenadeFinish();

	UFUNCTION(BlueprintCallable)
	void LaunchGrenade();
	//
	UFUNCTION(BlueprintCallable)
	void PauseGrenade();
	//
	// UFUNCTION(Server,Reliable)
	// void Server_PauseGrenade();
	//
	// UFUNCTION(Client,Reliable)
	// void Client_PauseGrenade();

	// bool IsPauseGrenade = false;

	UFUNCTION(Server, Reliable)
	void Server_LaunchGrenade(const FVector_NetQuantize& TargetPoint);

	FORCEINLINE int32 GetGrenades() const { return Grenades; }

	void AddWeaponAmmo(EWeaponType InType, int32 InAmmoCount);

	void InitializeSpeed(float InBaseSpeed, float InCrouchSpeed);

	FORCEINLINE AWeaponBase* GetEquippedWeapon() const { return EquippedWeapon; }
	FORCEINLINE bool GetIsHostGrenade() const { return bIsHostGrenade; }
	FORCEINLINE bool GetIslocallyReload() const { return bIslocallyReload; };
	FORCEINLINE void SetTheFlag(AWeaponBase* InWeapon) { TheFlag = InWeapon; };
	void SetIsHostGrenade(bool IsHost);
	void SwapWeapon();
	bool ShouldSwapWeapon() const;
	void StopMontageAnim(ECombatState LastCombatState);

	float GetCurrentEquippedWeaponDamage(bool bIsHead) const;

	UFUNCTION(BlueprintCallable)
	void FinishSwapWeapon();
	UFUNCTION(BlueprintCallable)
	void AnimSwapAttachWeapon();
	void SwapAttachWeapon();

protected:
	UFUNCTION(Server, Reliable)
	void Server_Fire(const FVector_NetQuantize TracePoint, const FVector_NetQuantize HitTargetPoint);
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Fire(const FVector_NetQuantize& HitTargetPoint);
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_RewindFire(const FServerSideRewindResult& RewindResult);
	void Local_Fire(const FVector& HitTargetPoint) const;


	UFUNCTION(Server, Reliable)
	void Server_ShotgunFire(const FShotgunFireParams& Params);
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_ShotgunFire(const FShotgunFireParams& Params);
	void Local_ShotgunFire(const FShotgunFireParams& Params);


	void ProjectileFire(const FVector& HitTargetPoint);
	void HitScanFire(const FVector& HitTargetPoint);
	void ShotgunFire(const FVector& HitTargetPoint);


	void TraceUnderCrosshair(FHitResult& HitResult);
	void GetTraceStartDirection(FVector& OutStart, FVector& OutDirection) const;

private:
	UPROPERTY()
	TObjectPtr<ABlasterCharacter> Character;

	UPROPERTY(ReplicatedUsing=OnRep_EquippedWeapon)
	TObjectPtr<AWeaponBase> EquippedWeapon;

	UPROPERTY(ReplicatedUsing=OnRep_SecondaryWeapon)
	TObjectPtr<AWeaponBase> SecondaryWeapon;

	UPROPERTY(ReplicatedUsing=OnRep_TheFlag)
	TObjectPtr<AWeaponBase> TheFlag;

	UFUNCTION()
	void OnRep_TheFlag();

	UPROPERTY()
	ABlasterPlayerController* Controller;
	UPROPERTY()
	ABlasterHUD* HUD;

	UPROPERTY(ReplicatedUsing=OnRep_HostGrenade)
	bool bIsHostGrenade = false;


	UPROPERTY(EditAnywhere, Category="MoveSpeed")
	float EquippedSpeedRate;

	UPROPERTY(EditAnywhere, Category="MoveSpeed")
	float AimingSpeedRate;

	UPROPERTY(EditAnywhere, category="FOV")
	float ZoomedInterpSpeed;

	UPROPERTY(ReplicatedUsing=OnRep_bIsAiming)
	bool bIsAiming;

	UFUNCTION()
	void OnRep_bIsAiming();

	bool bIsPressedAiming = false;

	UPROPERTY(ReplicatedUsing=OnRep_CarriedAmmoAmount)
	int32 CarriedAmmoAmount;

	UPROPERTY(EditAnywhere, Category="Ammo")
	int32 StartARAmmoAmount;

	UPROPERTY(EditAnywhere, Category="Ammo")
	int32 StartRocketAmount;

	UPROPERTY(EditAnywhere, Category="Ammo")
	int32 StartPistolAmount;

	UPROPERTY(EditDefaultsOnly, Category="Ammo")
	int32 StartSMGAmount;

	UPROPERTY(EditDefaultsOnly, Category="Ammo")
	int32 StartShotgunAmount;

	UPROPERTY(EditDefaultsOnly, Category="Ammo")
	int32 StartSniperRifleAmount;

	UPROPERTY(EditDefaultsOnly, Category="Ammo")
	int32 StartGrenadeAmount;


	UPROPERTY(EditDefaultsOnly, Category="Grenade")
	TSubclassOf<AProjectileActor> GrenadeProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category="Grenade")
	int32 MaxGrenades;

	UPROPERTY(EditDefaultsOnly, Category="Ammo")
	int32 MaxCarryAmmo = 500;


	UPROPERTY(ReplicatedUsing=OnRep_Grenades)
	int32 Grenades;

	UFUNCTION()
	void OnRep_Grenades();

	void UpdateGrenadesHUD();

	void InitializeWeaponCarriedAmmo();

	UPROPERTY(ReplicatedUsing=OnRep_CombatState)
	ECombatState CombatState = ECombatState::ECS_MAX;

	UFUNCTION()
	void OnRep_CombatState(ECombatState LastCombatState);


	UFUNCTION()
	void OnRep_EquippedWeapon(AWeaponBase* PreviousWeapon);

	UFUNCTION()
	void OnRep_SecondaryWeapon();

	void OnEquippedWeapon();
	void OnEquipSecondaryWeapon() const;
	void OnEquipFlagWeapon();

	UFUNCTION()
	void OnRep_HostGrenade();

	UFUNCTION(Server, Reliable)
	void Server_SendHostGrenade(bool IsHost);

	UFUNCTION()
	void OnRep_CarriedAmmoAmount();

	void UpdateCharacterSpeed();

	TMap<EWeaponType, int32> CarriedAmmoAmountMap;
	bool bIslocallyReload = false;

private:
	bool bFireButtonPressed;
	FTimerHandle FireTimerHandle;
	FTimerHandle DelayFireTimerHandle;

	void FireButtonOngoing();
	void FireStart();
	void FireFinish();
	void SetHUDCrosshairs(float DeltaTime);

	float CrosshairVelocityFactor;
	float CrosshairInAirFactor;
	float CrosshairAimingFactor;
	float CrosshairFireFactor;
	FHitResult HitTarget;

	float DefaultZoomedFOV;
	float CurrentZoomedFOV;
	FHUDPackage HUDPackage;


	float BaseSpeed;
	float BaseSpeedCrouch;

	float bIsCanFire;

	void ZoomedFOVInterp(float DeltaTime);
	bool CanFire();
	ABlasterCharacter* GetBlasterCharacter();
	ABlasterPlayerController* GetBlasterController();

	UFUNCTION(Server, Reliable)
	void Server_Reload();


	void HandleReload();
	int32 AmountToReload();
	void UpdateAmountValues();
	void UpdateShotgunAmountValues();

	void DropEquippedWeapon();
	void AttachRightWeapon(AActor* AttachToActor) const;
	void AttachLeftWeapon(AActor* AttachToActor) const;
	void AttachLeftFlag(AActor* AttachToActor);
	void AttachBackpack(AActor* AttachToActor) const;
	void ReloadEmptyWeapon();
	void UpdateCarriedAmmoAmount();
	void UpdateEquippedWeaponIconTitle();


	void ShowAttachGrenade(bool bShow);

	int32 BuildShotgunSeed(const FShotgunFireParams& Params);

	uint16 ShotIndex = 0; // 本地发号
	uint16 LastAcceptedShotIndex = 0; // 服务器权威计数

	UPROPERTY(ReplicatedUsing=OnRep_IsHoldingFlag)
	bool bIsHoldingFlag = false;

	UFUNCTION()
	void OnRep_IsHoldingFlag();
};
