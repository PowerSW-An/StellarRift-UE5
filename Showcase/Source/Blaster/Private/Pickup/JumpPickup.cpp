// Fill out your copyright notice in the Description page of Project Settings.


#include "Pickup/JumpPickup.h"

#include "ActorComponent/BuffComponent.h"
#include "Character/BlasterCharacter.h"


// Sets default values
AJumpPickup::AJumpPickup()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
}

// Called when the game starts or when spawned
void AJumpPickup::BeginPlay()
{
	Super::BeginPlay();
	
}

void AJumpPickup::OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	Super::OnPickupOverlap(OverlappedComponent, OtherActor, OtherComp, OtherBodyIndex, bFromSweep, SweepResult);
	if (ABlasterCharacter* Character = Cast<ABlasterCharacter>(OtherActor))
	{
		if (IsValid(Character->GetBuffComponent()))
		{
			Character->GetBuffComponent()->BuffJump(JumpZVelocityBuff,JumpBuffTime);
		}
	}
	Destroy();
}

// Called every frame
void AJumpPickup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

