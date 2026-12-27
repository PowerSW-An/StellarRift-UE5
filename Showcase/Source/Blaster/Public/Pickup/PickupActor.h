// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PickupActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class USoundCue;
class UNiagaraSystem;
class UNiagaraComponent;

UCLASS()
class BLASTER_API APickupActor : public AActor
{
	GENERATED_BODY()
	
public:	
	APickupActor();
	virtual void Tick(float DeltaTime) override;
	virtual void Destroyed() override;

protected:
	virtual void BeginPlay() override;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<USphereComponent> OverlapComponent;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<UStaticMeshComponent> PickupMeshComponent;
	
	UPROPERTY(EditAnywhere)
	TObjectPtr<USoundCue> PickupSound;
	
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UNiagaraSystem> PickupNiagaraSystem;
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UNiagaraComponent> PickupEffectComponent;
	
	UFUNCTION()
	virtual void OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult & SweepResult);
	
private:
	FTimerHandle BindOverlapTimer;
	
	void OnBindOverlapTimeFinished();
	
	float DelayBindOverlapTime = 0.25f;
};
