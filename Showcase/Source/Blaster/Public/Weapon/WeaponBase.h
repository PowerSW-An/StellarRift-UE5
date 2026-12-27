// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blaster/BlasterType.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Actor.h"
#include "WeaponBase.generated.h"

class ABlasterPlayerController;
class ABlasterCharacter;
class ACasting;
class UWidgetComponent;
class USkeletalMeshComponent;
class USphereComponent;
class UTexture2D;
class USoundCue;


UCLASS()
class BLASTER_API AWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AWeaponBase();
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;

	void ShowPickupWidget(bool bIsShow);
	void SetEquipState(EWeaponState InState);
	FORCEINLINE USkeletalMeshComponent* GetWeaponMesh() const { return WeaponMesh; };
	FORCEINLINE float GetFiringRate() const { return FiringRate; };


	virtual void Fire(const FVector HitTargetPoint);
	virtual void Dropped();
	virtual void SpendAmmo();
	virtual void SetHUDWeaponAmmo();
	virtual void OnRep_Owner() override;
	bool IsEmpty() const;
	bool IsLocalEmpty() const;
	bool IsFull() const;
	bool IsLocalFull() const;

	void AddAmount(int32 Amount);
	
	virtual void Destroyed() override;
	FVector TraceEndWithScatter(const FVector& HitTarget) const;

	//本地预测
	int32 ForecastAmount;

	//本地预测序列号
	int32 Sequence;
	
	bool bIsDestroyed = false;
	
	FVector GetMuzzleSocketLocation() const;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fire")
	float Damage;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly, Category = "Fire")
	float HeadDamage;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly, Category = "HUD")
	TObjectPtr<UTexture2D> WeaponIcon;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="HUD")
	FText WeaponTitle;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="HUD")
	FText WeaponTitle2;
	


public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crosshair")
	TObjectPtr<UTexture2D> CrosshairCenter;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crosshair")
	TObjectPtr<UTexture2D> CrosshairLeft;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crosshair")
	TObjectPtr<UTexture2D> CrosshairRight;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crosshair")
	TObjectPtr<UTexture2D> CrosshairTop;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crosshair")
	TObjectPtr<UTexture2D> CrosshairBottom;
	
	
	FORCEINLINE USphereComponent* GetAreaSphere() const { return AreaSphere; };
	FORCEINLINE UWidgetComponent* GetPickupWidget() const { return PickupWidget; };
	virtual UMeshComponent* GetShowMesh() const;


protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnAreaSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	                              UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
	                              const FHitResult& SweepResult);
	UFUNCTION()
	void OnAreaSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	                            UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
	

	ABlasterCharacter* GetBlasterCharacter();
	ABlasterPlayerController* GetBlasterPlayerController();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(AllowPrivateAccess = true))
	EWeaponType WeaponType;

	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Fire",meta=(AllowPrivateAccess=true))
	EFireType FireType;
	
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Rewind",meta=(AllowPrivateAccess=true))
	bool bUseServerRewind = false;
	
	UPROPERTY()
	ABlasterCharacter* BlasterCharacter;

	UPROPERTY()
	ABlasterPlayerController* BlasterPlayerController;
	
private:
	UPROPERTY(VisibleAnywhere, Category="Weapon")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, Category="Weapon")
	TObjectPtr<USphereComponent> AreaSphere;

	UPROPERTY(VisibleAnywhere, ReplicatedUsing=OnRep_WeaponState, Category="Weapon")
	EWeaponState WeaponState;

	UPROPERTY(VisibleAnywhere, Category="Weapon")
	TObjectPtr<UWidgetComponent> PickupWidget;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess=true))
	float FiringRate;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess=true))
	bool bAutomatic;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess=true))
	TObjectPtr<UAnimationAsset> FireAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Reload", meta=(AllowPrivateAccess = true))
	TObjectPtr<UAnimationAsset> ReloadAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess=true))
	TSubclassOf<ACasting> CastingClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess=true))
	float ZoomedFOV = 30.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess=true))
	float ZoomInterpSpeed = 20.f;


	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing=OnRep_AmmoAmount, Category="Fire",
		meta=(AllowPrivateAccess=true))
	int32 AmmoAmount;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fire", meta=(AllowPrivateAccess=true))
	int32 MagCapacity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Montage", meta=(AllowPrivateAccess=true))
	FName ReloadSectionName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(AllowPrivateAccess=true))
	USoundCue* EquippedSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(AllowPrivateAccess=true))
	USoundCue* EmptySound;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Sound",meta=(AllowPrivateAccess = true))
	USoundCue* ReloadSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Physical", meta=(AllowPrivateAccess=true))
	bool bIsEquippedPhysical;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Aiming", meta=(AllowPrivateAccess = true))
	float MouseAimingRate = 1.f;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Depth",meta=(AllowPrivateAccess = true))
	int32 DepthStencilVal;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Throwing",meta=(AllowPrivateAccess = true))
	FName ThrowHandSockName = FName("LeftHandSocket");
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Rotator",meta=(AllowPrivateAccess = true))
	float BaseRotator = 45.f;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Team",meta=(AllowPrivateAccess=true))
	ETeamType TeamType = ETeamType::ET_None;
	

	UFUNCTION()
	void OnRep_AmmoAmount(int32 LastAmmoAmount);


	UFUNCTION()
	void OnRep_WeaponState();

	void UpdateWeaponState();
	void OnEquippedWeaponState();
	void OnDropWeaponState();
	

	UFUNCTION()
	void OnDroppedMeshSleep(UPrimitiveComponent* SleepingComponent, FName BoneName);

	UFUNCTION(Client, Reliable)
	void Client_ReceiveAuthAmmo(int32 InAmmoAmount);

public:
	FORCEINLINE float GetZoomedFOV() const { return ZoomedFOV; };
	FORCEINLINE float GetZoomInterpSpeed() const { return ZoomInterpSpeed; };
	FORCEINLINE bool GetIsAutomatic() const { return bAutomatic; };
	FORCEINLINE EWeaponType GetWeaponType() const { return WeaponType; };
	FORCEINLINE FName GetReloadSectionName() const { return ReloadSectionName; };
	FORCEINLINE int32 GetAmmoAmount() const { return AmmoAmount; };
	FORCEINLINE int32 GetMagCapacity() const { return MagCapacity; };
	FORCEINLINE float GetMouseAimingRate() const { return MouseAimingRate; };
	FORCEINLINE FName GetThrowHandSockName() const { return ThrowHandSockName; };
	FORCEINLINE EFireType GetFireType() const { return FireType; };
	FORCEINLINE bool GetUseServerRewind() const {return bUseServerRewind; };
	FORCEINLINE ETeamType GetTeamType() const { return TeamType; };

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_ShotFX(const FVector_NetQuantize& ImpactPoint, const FVector_NetQuantizeNormal& ImpactNormal) const;


	void PlayEquippedSound() const;
	void PlayEmptySound() const;

	void PlayReloadAnimMontage() const;
	void PlayReloadSound() const;
	bool ShouldUseScatter();

protected:
	virtual void PlayImpactShotFX(const FVector_NetQuantize& ImpactPoint,
	                              const FVector_NetQuantizeNormal& ImpactNormal) const;

	ABlasterCharacter* GetWeaponOwner() const;
	ABlasterPlayerController* GetWeaponOwnerController() const;
	
	void SetEnabledCustomDepth(bool bEnabled) const;
	
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Scatter")
	float DistanceToSphere;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Scatter")
	float SphereRadius;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Scatter")
	bool bUseScatter;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Scatter")
	bool bIsAimingUseScatter;
	
	
};
