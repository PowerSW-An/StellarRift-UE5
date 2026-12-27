// Fill out your copyright notice in the Description page of Project Settings.


#include "Pickup/AmmoPickup.h"

#include "ActorComponent/CombatComponent.h"
#include "Character/BlasterCharacter.h"
#include "Components/SphereComponent.h"
#include "Weapon/WeaponBase.h"


// Sets default values
AAmmoPickup::AAmmoPickup()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	PickupMeshComponent->SetRenderCustomDepth(true);
	PickupMeshComponent->SetCustomDepthStencilValue(CUSTOM_DEPTH_PURPLE);
	PickupMeshComponent->SetRelativeScale3D(FVector(3.f));

	OverlapComponent->AddLocalOffset(FVector(0.0f, 0.0f, 85.0f));
}

// Called when the game starts or when spawned
void AAmmoPickup::BeginPlay()
{
	Super::BeginPlay();
}

void AAmmoPickup::OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                  UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
                                  const FHitResult& SweepResult)
{
	Super::OnPickupOverlap(OverlappedComponent, OtherActor, OtherComp, OtherBodyIndex, bFromSweep, SweepResult);
	if (IsValid(OtherActor))
	{
		if (ABlasterCharacter* BlasterCharacter = Cast<ABlasterCharacter>(OtherActor))
		{
			if (IsValid(BlasterCharacter->GetCombatComponent()) && IsValid(
				BlasterCharacter->GetCombatComponent()->GetEquippedWeapon()))
			{
				BlasterCharacter->GetCombatComponent()->AddWeaponAmmo(WeaponType, AmmoCount);
				Destroy();
			}
		}
	}
}

// Called every frame
void AAmmoPickup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (IsValid(OverlapComponent))
	{
		OverlapComponent->AddWorldRotation(FRotator(0.0f, BaseRotatorRate * DeltaTime, 0.0f));
	}
}
