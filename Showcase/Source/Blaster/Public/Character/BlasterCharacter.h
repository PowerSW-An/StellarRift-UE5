// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputActionValue.h"
#include "Blaster/BlasterType.h"
#include "Components/TimelineComponent.h"
#include "GameFramework/Character.h"
#include "Interface/InteractWithCrosshairsInterface.h"
#include "BlasterCharacter.generated.h"

class UNiagaraSystem;
class UBoxComponent;
class UBuffComponent;
class ABlasterHUD;
class ABlasterPlayerState;
class UTimelineComponent;
class ABlasterPlayerController;
class UCombatComponent;
class AWeaponBase;
class UWidgetComponent;
class UInputAction;
class UInputMappingContext;
class UCameraComponent;
class USpringArmComponent;
class UCurveFloat;
class ULagCompensationComponent;
class UNiagaraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLeftGame);

UCLASS()
class BLASTER_API ABlasterCharacter : public ACharacter, public IInteractWithCrosshairsInterface
{
	GENERATED_BODY()

public:
	ABlasterCharacter();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;

	void SetOverlappingWeapon(AWeaponBase* InWeapon);
	bool IsEquippedWeapon() const;
	bool IsAiming() const;
	virtual void Jump() override;
	void PlayFireAnimMontage(bool bIsAiming) const;
	void PlayElimAnimMontage() const;
	void PlayHitReactAnimMontage() const;
	void PlaySwapWeaponAnimMontage() const;
	UCameraComponent* GetFollowCamera() const;

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHitReactAnimMontage() const;

	void PlayReloadAnimMontage() const;

	void PlayThrowingGrenadeAnimMontage() const;
	void PauseThrowingGrenadeAnimMontage() const;
	void ResumeThrowingGrenadeAnimMontage() const;
	void StopReloadAnimMontage() const;
	void StopThrowingGrenadeAnimMontage() const;
	

	UFUNCTION(BlueprintImplementableEvent)
	void ShowSniperScopeWidget(bool bIsShow);

	void AddHealth(float HealAmount);
	void AddShield(float ShieldAmount);

	void SetCharacterMovementSpeed(float InBaseSpeed, float InCrouchSpeed);
	
	void SetTeamColor(const ETeamType& InType);
	AWeaponBase* GetTheFlag() const;
	
	
	FRotator GetAimRotation() const;

public:
	virtual void BeginPlay() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void PawnClientRestart() override;
	virtual void PostInitializeComponents() override;
	virtual void Destroyed() override;
	virtual void NotifyControllerChanged() override;

private:
	UPROPERTY(VisibleAnywhere, Category="Camera")
	TObjectPtr<USpringArmComponent> CameraSpringArm;

	UPROPERTY(VisibleAnywhere, Category="Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Widget", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UWidgetComponent> OverheadWidget;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UCombatComponent> CombatComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Buff", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UBuffComponent> BuffComponent;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Lag",meta=(AllowPrivateAccess = "true"))
	TObjectPtr<ULagCompensationComponent> LagCompensationComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Grenade", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UStaticMeshComponent> GrenadeMeshComp;


	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> EquippedAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combat", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combat", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combat", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> ThrowingGrenadeAction;

	UPROPERTY(ReplicatedUsing=OnRep_OverlappingWeapon)
	TObjectPtr<AWeaponBase> OverlappingWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Move", meta=(AllowPrivateAccess = "true"))
	float TurningTime;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UAnimMontage> FireAnimMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HitReact", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UAnimMontage> HitReactAnimMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Elim", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UAnimMontage> ElimMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combat", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UAnimMontage> ReloadMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UAnimMontage> ThrowingGrenadeMontage;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Swap", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UAnimMontage> SwapMontage;

	UPROPERTY(EditAnywhere, Category="Camera")
	float CameraThreshold = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category=Health, meta=(AllowPrivateAccess = "true"))
	float MaxHealth = 100.f;

	UPROPERTY(ReplicatedUsing=OnRep_CurrentHealth, VisibleAnywhere, Category=Health)
	float CurrentHealth = 100.f;

	UPROPERTY(ReplicatedUsing=OnRep_CurrentShield, EditDefaultsOnly, Category=Shield)
	float CurrentShield = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category=Shield, meta=(AllowPrivateAccess = "true"))
	float MaxShield = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Request", meta=(AllowPrivateAccess = "true"))
	float RequestDelayTime = 3.f;

	UPROPERTY(VisibleAnywhere, Category="Dissolve")
	TObjectPtr<UTimelineComponent> DissolveTimeline;

	UPROPERTY(EditAnywhere, Category="Dissovle")
	TObjectPtr<UCurveFloat> DissolveCurve;

	UPROPERTY(VisibleAnywhere, Category="Dissolve")
	TObjectPtr<UMaterialInstanceDynamic> DissolveMaterialInstanceDynamic;

	UPROPERTY(VisibleAnywhere, Category="Dissolve")
	TObjectPtr<UMaterialInstance> DissolvedMaterialInstance;
	
	UPROPERTY(EditDefaultsOnly,Category="Team")
	TObjectPtr<UMaterialInstance> BlueMatInstance;
	
	UPROPERTY(EditDefaultsOnly,Category="Team")
	TObjectPtr<UMaterialInstance> RedMatInstance;
	
	UPROPERTY(EditDefaultsOnly,Category="Team")
	TObjectPtr<UMaterialInstance> DissolveBlueMatInstance;
	
	UPROPERTY(EditDefaultsOnly,Category="Team")
	TObjectPtr<UMaterialInstance> DissolveRedMatInstance;

	UPROPERTY(EditAnywhere, Category="Elim")
	TObjectPtr<UParticleSystem> ElimBot;

	UPROPERTY(VisibleAnywhere, Category="Elim")
	TObjectPtr<UParticleSystemComponent> ElimBotComponent;

	UPROPERTY(EditAnywhere, Category="Elim")
	TObjectPtr<USoundBase> ElimBotSound;

	UPROPERTY(EditAnywhere, Category="Weapon")
	TSubclassOf<AWeaponBase> DefaultWeaponClass;
	
	UPROPERTY(EditDefaultsOnly,Category="Crown")
	TObjectPtr<UNiagaraSystem> CrownSystem;
	
	UPROPERTY(VisibleAnywhere,Category="Crown")
	TObjectPtr<UNiagaraComponent> CrownSystemComponent;

	//
	// FOnTimelineEvent DissolveTimelineFinishedEvent;
	//
	// // 声明回调函数（必须无参数）
	// UFUNCTION()
	// void OnDissolveTimelineFinished();

	UPROPERTY
	(Replicated)
	bool bDisableGameplay;


	float MouseAimingRate = 1.f;


	UFUNCTION()
	void OnRep_OverlappingWeapon(AWeaponBase* OldWeaponBase);

	UFUNCTION()
	void OnRep_CurrentHealth(float LastHealth);

	UFUNCTION()
	void OnRep_CurrentShield(float LastShield);

	UFUNCTION(Server, Reliable)
	void Server_EquipButtonPressed();


private:
	void OnLook(const FInputActionValue& Value);
	void OnMove(const FInputActionValue& Value);

	void OnEquip();

	void OnCrouchButtonPressed();
	void OnUnCrouchButtonReleased();

	void OnAimButtonPressed();
	void OnAimButtonReleased();

	void OnFireButtonPressed();
	void OnFireButtonReleased();

	void OnReloadButtonPressed();

	void OnTrowingGrenadePressed();
	void OnTrowingGrenadeReleased();

	void UpdateAimOffset(float DeltaTime);
	void UpdateTurningInPlace(float DeltaTime);
	void HideCameraIfCharacterClose();
	void HideOrShowEquippedWeapon(AWeaponBase* InWeapon,bool IsShow);

	void SimProxiesTurn();
	void CalculateAO_Pitch();
	float CalculateSpeed();
	UFUNCTION()
	void ReceiveDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy,
	                   AActor* DamageCauser);

	void SpawnDefaultWeapon();
	
	bool UpdateHealthHUD();
	void UpdateShieldHUD();
	void UpdateWeaponAmmoHUD();


	void StartDissolve();
	UFUNCTION()
	void UpdateDissolveMaterial(float Output);

	void PollInit();
	
	/**Hit Box used For Server-side rewind**/
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> HeadBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> PelvisBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Spine_02Box;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Spine_03Box;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> BackpackBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> BlanketBox;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> UpperArm_LBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> LowerArm_LBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Hand_LBox;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> UpperArm_RBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> LowerArm_RBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Hand_RBox;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Thigh_LBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Calf_LBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Foot_LBox;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Thigh_RBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Calf_RBox;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UBoxComponent> Foot_RBox;
	
	void InitializeServerRewindBoxComponents();

private:
	float AO_Yaw;
	float AO_Pitch;
	FRotator StartAimRotation;
	float InterpAO_Yaw;
	ETurningInPlace TurningInPlace;

	bool bRotateRootBase;
	float TurnThreshold = 0.5;
	FRotator ProxyRotationLastFrame;
	FRotator ProxyRotation;
	float ProxyYaw;
	float TimeSinceLastMovementReplication;

	bool bIsInitializedHealth = false;
	bool bIsElim = false;

	FTimerHandle RequestDelayTimerHandle;
	void RequestDelayFinish();

	FOnTimelineFloat DissolveTrace;

	UPROPERTY()
	ABlasterPlayerController* BlasterPlayerController;
	UPROPERTY()
	ABlasterPlayerState* BlasterPlayerState;

	UFUNCTION(BlueprintPure)
	ABlasterPlayerController* GetBlasterPlayerController();

	UFUNCTION(BlueprintPure)
	ABlasterHUD* GetBlasterHUD();

	void RotateInPlace(float DeltaTime);
	
	bool bIsTrowingGrenadePressed = false;
	
	void DestroyOrDropWeapon(AWeaponBase* InWeapon);
	void DestroyOrDropWeapons();

public:
	FORCEINLINE float GetAO_Yaw() const { return AO_Yaw; }
	FORCEINLINE float GetAO_Pitch() const { return AO_Pitch; }
	AWeaponBase* GetEquippedWeapon() const;
	AWeaponBase* GetSecondaryWeapon() const;
	FORCEINLINE ETurningInPlace GetTurningInPlace() const { return TurningInPlace; }
	FHitResult GetCombatHitResult() const;
	FORCEINLINE bool GetIsElim() const { return bIsElim; }
	FORCEINLINE bool ShouldRotateRootBone() const { return bRotateRootBase; }
	FORCEINLINE float GetCurrentHealth() const { return CurrentHealth; }
	FORCEINLINE float GetMaxHealth() const { return MaxHealth; }
	FORCEINLINE float GetCurrentShield() const { return CurrentShield; }
	FORCEINLINE float GetMaxShield() const { return MaxShield; }
	FORCEINLINE bool GetDisableGameplay() const { return bDisableGameplay; }
	FORCEINLINE void SetDisableGameplay(bool DisableGameplay) { bDisableGameplay = DisableGameplay; }
	FORCEINLINE UCombatComponent* GetCombatComponent() const { return CombatComponent; }
	FORCEINLINE UStaticMeshComponent* GetGrenadeMesh() const { return GrenadeMeshComp; }
	FORCEINLINE UBuffComponent* GetBuffComponent() const { return BuffComponent; }
	FORCEINLINE bool GetIsTrowingGrenadePressed() const { return bIsTrowingGrenadePressed; }
	FORCEINLINE ULagCompensationComponent* GetLagCompensationComponent() const { return LagCompensationComponent; }
	UAnimInstance* GetAnimInstance() const;
	bool GetIsHoldingFlag() const;
	void SetIsHoldingFlag(bool bIsHoldingFlag) const;
	ETeamType GetTeamType();
	
	
	UFUNCTION(NetMulticast,Reliable)
	void MulticastGainTheCrown();
	
	UFUNCTION(NetMulticast,Reliable)
	void MulticastLoseTheCrown();
	
	
	UFUNCTION(Server,Reliable)
	void Server_LeftGame();
	

	virtual void OnRep_ReplicatedMovement() override;
	void SetMouseAimingRate(float InRate);
	void ResetMouseAimingRate();

	void Elim(bool bLeftGame);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastElim(bool bLeftGame);

	ECombatState GetCombatState() const;
	UPROPERTY()
	TMap<FName,UBoxComponent*> HitBoxMap;
	
	bool bFinishedSwapping = true;
	bool bIsLeftGame = false;
	
	FOnLeftGame OnLeftGame;
};
