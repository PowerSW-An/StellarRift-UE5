// Fill out your copyright notice in the Description page of Project Settings.


#include "Pickup/PickupActor.h"

#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Blaster/BlasterType.h"
#include "Components/SphereComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundCue.h"

// Sets default values
APickupActor::APickupActor()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	OverlapComponent = CreateDefaultSubobject<USphereComponent>(TEXT("OverlapComponent"));
	OverlapComponent->SetupAttachment(RootComponent);
	OverlapComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	OverlapComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	OverlapComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	OverlapComponent->SetSphereRadius(150.f);
	OverlapComponent->SetCollisionObjectType(ECC_Pickup);

	PickupMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMeshComponent"));
	PickupMeshComponent->SetupAttachment(OverlapComponent);
	PickupMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PickupMeshComponent->SetCollisionObjectType(ECC_Pickup);
	
	PickupEffectComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("PickupEffectComponent"));
	PickupEffectComponent->SetupAttachment(OverlapComponent);
	PickupEffectComponent->SetCollisionObjectType(ECC_Pickup);
}

// Called when the game starts or when spawned
void APickupActor::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(BindOverlapTimer,this,&APickupActor::OnBindOverlapTimeFinished,DelayBindOverlapTime);
	}
}

void APickupActor::OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                   UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
                                   const FHitResult& SweepResult)
{
}

void APickupActor::OnBindOverlapTimeFinished()
{
	if (IsValid(OverlapComponent))
	{
		OverlapComponent->OnComponentBeginOverlap.AddDynamic(this, &APickupActor::OnPickupOverlap);
	}
}

// Called every frame
void APickupActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

void APickupActor::Destroyed()
{
	if (IsValid(PickupSound))
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickupSound, GetActorLocation());
	}
	if (IsValid(PickupNiagaraSystem))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, PickupNiagaraSystem, PickupEffectComponent->GetComponentLocation(),
													   GetActorRotation());
	}
	Super::Destroyed();
}
