// Fill out your copyright notice in the Description page of Project Settings.


#include "GameMode/TeamGameMode.h"

#include "EngineUtils.h"
#include "Character/BlasterCharacter.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameState/BlasterGameState.h"
#include "Kismet/GameplayStatics.h"
#include "PlayerController/BlasterPlayerController.h"
#include "PlayerStates/BlasterPlayerState.h"
#include "PlayerStates/TeamPlayerState.h"


ATeamGameMode::ATeamGameMode()
{
	bIsTeamMatch = true;
}

void ATeamGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	// ABlasterPlayerState* BlasterPlayerState = Cast<ABlasterPlayerState>(NewPlayer->PlayerState);
	// AddTeam(BlasterPlayerState);
}

void ATeamGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);
	ABlasterPlayerState* BlasterPlayerState = Cast<ABlasterPlayerState>(Exiting->PlayerState);
	RemoveTeam(BlasterPlayerState);
}

float ATeamGameMode::CalculateDamage(const ABlasterCharacter* AttackActor, const ABlasterCharacter* VictimActor,
                                     float BaseDamage)
{
	if (!IsValid(AttackActor) || !IsValid(VictimActor)) return BaseDamage;
	const ABlasterPlayerState* AttackPlayerState = Cast<ABlasterPlayerState>(AttackActor->GetPlayerState());
	const ABlasterPlayerState* VictimPlayerState = Cast<ABlasterPlayerState>(VictimActor->GetPlayerState());
	if (!IsValid(AttackPlayerState) || !IsValid(VictimPlayerState)) return BaseDamage;
	if (AttackPlayerState == VictimPlayerState) return BaseDamage;

	if (AttackPlayerState->GetTeamType() == VictimPlayerState->GetTeamType())
	{
		return 0.f;
	}
	else
	{
		return BaseDamage;
	}
}

void ATeamGameMode::InitSeamlessTravelPlayer(AController* NewController)
{
	if (IsValid(NewController))
	{
		AddTeam(Cast<ABlasterPlayerState>(NewController->PlayerState));
	}
	Super::InitSeamlessTravelPlayer(NewController);
}

FString ATeamGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId,
                                     const FString& Options, const FString& Portal)
{
	if (IsValid(NewPlayerController))
	{
		AddTeam(Cast<ABlasterPlayerState>(NewPlayerController->PlayerState));
	}
	return Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
}

void ATeamGameMode::HandleMatchHasStarted()
{
	Super::HandleMatchHasStarted();
	// ABlasterGameState* BlasterGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	// if (!IsValid(BlasterGameState)) return;
	// for (APlayerState* PlayerState : BlasterGameState->PlayerArray)
	// {
	// 	AddTeam(Cast<ABlasterPlayerState>(PlayerState));
	// }
}

void ATeamGameMode::PlayerEliminated(ABlasterCharacter* ElimActor, ABlasterPlayerController* ElimPlayerController,
                                     ABlasterPlayerController* AttackController)
{
	Super::PlayerEliminated(ElimActor, ElimPlayerController, AttackController);
	UpdateTeamScore(ElimPlayerController, AttackController);
}

bool ATeamGameMode::IsStartFree(const APlayerStart* Start, float Radius, float HalfHeight) const
{
	if (!IsValid(Start) || !IsValid(GetWorld())) return false;

	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_SkeletalMesh);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TeamStartOccupancy), false);

	const bool bBlock = GetWorld()->OverlapAnyTestByObjectType(Start->GetActorLocation(), FQuat::Identity, ObjParams,
	                                                           FCollisionShape::MakeCapsule(Radius, HalfHeight),
	                                                           Params);
	return !bBlock;
}

void ATeamGameMode::GetSpawnCapsuleSize(AController* Player, float& OutRadius, float& OutHalfHeight)
{
	OutRadius = 42.f;
	OutHalfHeight = 96.f;

	UClass* PawnClass = GetDefaultPawnClassForController(Player);
	const ACharacter* PawnCDO = PawnClass ? Cast<ACharacter>(PawnClass->GetDefaultObject()) : nullptr;
	if (PawnCDO && PawnCDO->GetCapsuleComponent())
	{
		OutRadius = PawnCDO->GetCapsuleComponent()->GetScaledCapsuleRadius();
		OutHalfHeight = PawnCDO->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
}


AActor* ATeamGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (!IsValid(GetWorld())) return nullptr;
	if (!IsValid(Player)) return Super::ChoosePlayerStart_Implementation(nullptr);
	if (APlayerStart* PlayerStart = GetTeamPlayerStart(Player->GetPlayerState<ABlasterPlayerState>()))
	{
		return PlayerStart;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void ATeamGameMode::RequestRespawn(ACharacter* Character, AController* Controller)
{
	if (IsValid(Character))
	{
		Character->Reset();
		Character->Destroy();
	}
	if (IsValid(Controller))
	{
		// 不能用 RestartPlayer：它会走 FindPlayerStart → 复用登录时缓存的 StartSpot
		if (APlayerStart* Start = GetTeamPlayerStart(Controller->GetPlayerState<ABlasterPlayerState>()))
		{
			RestartPlayerAtPlayerStart(Controller, Start);
		}
		else
		{
			RestartPlayer(Controller);
		}
	}
}

void ATeamGameMode::AddTeam(ABlasterPlayerState* InPlayer) const
{
	if (!IsValid(InPlayer)) return;
	ABlasterGameState* BlasterGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	if (!IsValid(BlasterGameState)) return;
	if (InPlayer->GetTeamType() == ETeamType::ET_None)
	{
		if (BlasterGameState->BlueTeamPlayerStateArray.Num() >= BlasterGameState->RedTeamPlayerStateArray.Num())
		{
			InPlayer->SetTeamType(ETeamType::ET_Red);
			BlasterGameState->RedTeamPlayerStateArray.AddUnique(InPlayer);
		}
		else
		{
			InPlayer->SetTeamType(ETeamType::ET_Blue);
			BlasterGameState->BlueTeamPlayerStateArray.AddUnique(InPlayer);
		}
	}
}


void ATeamGameMode::RemoveTeam(ABlasterPlayerState* InPlayer) const
{
	if (!IsValid(InPlayer)) return;
	ABlasterGameState* BlasterGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	if (!IsValid(BlasterGameState)) return;
	if (BlasterGameState->BlueTeamPlayerStateArray.Contains(InPlayer))
	{
		BlasterGameState->BlueTeamPlayerStateArray.Remove(InPlayer);
	}
	if (BlasterGameState->RedTeamPlayerStateArray.Contains(InPlayer))
	{
		BlasterGameState->RedTeamPlayerStateArray.Remove(InPlayer);
	}
}

APlayerStart* ATeamGameMode::GetTeamPlayerStart(const ABlasterPlayerState* InPlayer)
{
	if (!IsValid(InPlayer) || !IsValid(GetWorld())) return nullptr;
	const ETeamType TeamType = InPlayer->GetTeamType();
	TArray<APlayerStart*> PlayerStartArray;
	TArray<APlayerStart*> TeamPlayerStartArray;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		APlayerStart* PlayerStart = *It;
		if (!IsValid(PlayerStart)) continue;;
		PlayerStartArray.Add(PlayerStart);

		if (const ATeamPlayerState* TeamPlayerStart = Cast<ATeamPlayerState>(PlayerStart))
		{
			if (TeamPlayerStart->GetTeamType() == TeamType)
			{
				TeamPlayerStartArray.Add(PlayerStart);
			}
		}
	}

	TArray<APlayerStart*>& PlayerStartPool = TeamPlayerStartArray.Num() > 0
		                                         ? TeamPlayerStartArray
		                                         : PlayerStartArray;
	if (PlayerStartPool.Num() == 0) return nullptr;
	for (int32 i = 0; i < PlayerStartPool.Num(); ++i)
	{
		PlayerStartPool.Swap(i, FMath::RandRange(0, i));
	}
	float Radius, HalfHeight;
	GetSpawnCapsuleSize(InPlayer->GetPlayerController(), Radius, HalfHeight);

	for (APlayerStart* Start : PlayerStartPool)
	{
		if (IsStartFree(Start, Radius, HalfHeight))
		{
			return Start;
		}
	}
	return PlayerStartPool[0];
}

void ATeamGameMode::UpdateTeamScore(const ABlasterPlayerController* ElimPlayerController,
                                    const ABlasterPlayerController* AttackController) const
{
	if (!bIsTeamMatch || !IsValid(ElimPlayerController) || !IsValid(AttackController)) return;
	if (ElimPlayerController == AttackController) return;
	const ABlasterPlayerState* ElimPlayState = ElimPlayerController->GetPlayerState<ABlasterPlayerState>();
	const ABlasterPlayerState* AttackPlayState = AttackController->GetPlayerState<ABlasterPlayerState>();
	if (!IsValid(ElimPlayState) || !IsValid(AttackPlayState)) return;

	if (AttackPlayState->GetTeamType() == ElimPlayState->GetTeamType()) return;
	CalculateTeamScore(AttackPlayState->GetTeamType());
}

void ATeamGameMode::CalculateTeamScore(const ETeamType& AttackerTeam) const
{
	ABlasterGameState* BlasterGameState = Cast<ABlasterGameState>(UGameplayStatics::GetGameState(this));
	if (!IsValid(BlasterGameState)) return;
	if (AttackerTeam == ETeamType::ET_Blue)
	{
		BlasterGameState->AddBlueTeamScore();
	}
	else if (AttackerTeam == ETeamType::ET_Red)
	{
		BlasterGameState->AddRedTeamScore();
	}
}

UClass* ATeamGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (!IsValid(InController))
	{
		return Super::GetDefaultPawnClassForController_Implementation(InController);
	}
	const ABlasterPlayerState* PlayerState = InController->GetPlayerState<ABlasterPlayerState>();
	if (IsValid(PlayerState))
	{
		switch (PlayerState->GetTeamType())
		{
		case ETeamType::ET_Blue:
			if (BlueTeamCharacterClass)
			{
				return BlueTeamCharacterClass.Get();
			}
			break;
		case ETeamType::ET_Red:
			if (RedTeamCharacterClass)
			{
				return RedTeamCharacterClass.Get();
			}
		default: break;
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}
