// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blaster/BlasterType.h"
#include "ProjectileActor.generated.h"

class UBoxComponent;
class UProjectileMovementComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USoundCue;
class USoundAttenuation;
class UAudioComponent;
class URocketMovementComponent;
UCLASS()
class BLASTER_API AProjectileActor : public AActor
{
	GENERATED_BODY()
	
public:	
	AProjectileActor();
	virtual void Tick(float DeltaTime) override;
	virtual void Destroyed() override;
	
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UParticleSystem> ImpactParticle;
	
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<USoundCue> ImpactSoundCue;
	
	bool bUseServerSideRewind = false;
	FVector_NetQuantize TraceStart;
	FVector_NetQuantize100 InitialVelocity;
	
	UPROPERTY(EditAnywhere)
	float InitialSpeed = 15000;
	
	UPROPERTY(EditAnywhere)
	float Damage = 20.f;
	
	UPROPERTY(EditAnywhere)
	float HeadDamage = 40.f;
	
	
	
	UPROPERTY()
	TArray<FVector> TrailLocations;
	
	UPROPERTY()
	TArray<float> TrailTimes;
	
	float FirServerTime = 0.f;
	FVector FireOrigin = FVector::ZeroVector;
	FVector FireVelocity = FVector::ZeroVector;
	
	bool bRewindResolved = false;

protected:
	virtual void BeginPlay() override;
	UFUNCTION()
	virtual void OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	
	UPROPERTY(VisibleAnywhere)
	UNiagaraComponent* TrailSystemComponent;
	
	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* ProjectileMesh;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> CollisionBox;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAudioComponent> ProjectileSoundComponent;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<URocketMovementComponent> RocketMovementComponent;
	
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UParticleSystem> Trace;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UParticleSystemComponent> TraceComponent;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<UNiagaraSystem> TrailSystem;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess=true))
	float DamageInnerRadius;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess=true))
	float DamageOuterRadius;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess=true))
	float MinDamage;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess=true))
	float DestroyTime = 3.f;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess=true))
	TObjectPtr<USoundCue> ProjectileLoopSound;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess=true))
	TObjectPtr<USoundAttenuation> ProjectileLoopAttenuation;
	
	void PlayShotFX() const;
	
	UFUNCTION(NetMulticast,Reliable)
	void Multicast_ShotFX();
	
	void StartDestroyTimer();
	void DestroyTimerFinished();
	FTimerHandle DestroyTimer;
	
	UFUNCTION(NetMulticast,Unreliable)
	void Multicast_RemoveFXAndSound() const;
	
	void ExplodeDamage();
	
	
	void ShowDebugPredictProjectPath();
	
	void ApplyDamageHit(AActor* OtherActor,bool bIsHead) const;
	
	
	/** 把当前位置/时刻补进轨迹末尾 */
	void AppendTrailPoint();

	/** 终局重放：整条轨迹对历史帧逐段判定，取最早命中并结算 */
	EProjectileRewindResult TryResolveByReplay();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	static constexpr int32 TrailMaxPoints = 120;        // 60Hz 下约 2 秒
	static constexpr float TrailMinInterval = 0.004f;   // 同帧去重
	
	
	

};
