// Fill out your copyright notice in the Description page of Project Settings.


#include "GameMode/BlasterGameModeBase.h"

#include "Character/BlasterCharacter.h"
#include "GameFramework/PlayerStart.h"
#include "GameState/BlasterGameState.h"
#include "Kismet/GameplayStatics.h"
#include "PlayerController/BlasterPlayerController.h"
#include "PlayerStates/BlasterPlayerState.h"



namespace MatchState
{
	const FName Cooldown = FName(TEXT("Cooldown"));
}

ABlasterGameModeBase::ABlasterGameModeBase()
{
	bDelayedStart = true;
}

void ABlasterGameModeBase::BeginPlay()
{
	Super::BeginPlay();
	LevelStartTime = GetWorld()->GetTimeSeconds();
}

void ABlasterGameModeBase::OnMatchStateSet()
{
	Super::OnMatchStateSet();
	for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
	{
		ABlasterPlayerController* BlasterPlayerController = Cast<ABlasterPlayerController>(*It);
		if (IsValid(BlasterPlayerController))
		{
			BlasterPlayerController->OnMatchStateSet(MatchState,bIsTeamMatch);
		}
	}
}

void ABlasterGameModeBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (MatchState == MatchState::WaitingToStart)
	{
		CountdownTime = WarmupTime - GetWorld()->GetTimeSeconds() + LevelStartTime;
		if (CountdownTime <= 0.f)
		{
			StartMatch();
		}
	}
	else if (MatchState == MatchState::InProgress)
	{
		CountdownTime = WarmupTime + MatchTime - GetWorld()->GetTimeSeconds() + LevelStartTime;
		if (CountdownTime <= 0.f)
		{
			SetMatchState(MatchState::Cooldown);
		}
	}
	else if (MatchState == MatchState::Cooldown)
	{
		CountdownTime = WarmupTime + MatchTime + CooldownTime - GetWorld()->GetTimeSeconds() + LevelStartTime;
		if (CountdownTime <= 0.f)
		{
			RestartGame();
		}
	}
}

float ABlasterGameModeBase::CalculateDamage(const ABlasterCharacter* AttackActor, const ABlasterCharacter* VictimActor, float BaseDamage)
{
	return BaseDamage;
}


void ABlasterGameModeBase::PlayLeftGame(ABlasterPlayerState* LeftPlayerState) const
{
	if (!IsValid(LeftPlayerState)) return;
	ABlasterGameState* BlasterGameState = GetGameState<ABlasterGameState>();
	if (IsValid(BlasterGameState))
	{
		BlasterGameState->RemoveTopScore(LeftPlayerState);
	}
	ABlasterCharacter* LeftCharacter = Cast<ABlasterCharacter>(LeftPlayerState->GetPawn());
	if (IsValid(LeftCharacter))
	{
		LeftCharacter->Elim(true);
	}
}

void ABlasterGameModeBase::PlayerEliminated(ABlasterCharacter* ElimActor,
                                            ABlasterPlayerController* ElimPlayerController,
                                            ABlasterPlayerController* AttackController)
{
	// 这里原来直接解引用 AttackController / ElimPlayerController，任一为空都会崩；
	// 而且攻击者可能真的为空（比如弹道 Instigator 失效、击杀者已断开），那种情况下死亡本身仍然要处理。
	ABlasterPlayerState* AttackPlayerState = IsValid(AttackController)
		                                         ? AttackController->GetPlayerState<ABlasterPlayerState>()
		                                         : nullptr;
	ABlasterPlayerState* VictimPlayerState = IsValid(ElimPlayerController)
		                                         ? ElimPlayerController->GetPlayerState<ABlasterPlayerState>()
		                                         : nullptr;

	// 击杀加分：必须"有攻击者"且"不是自己杀自己"
	if (IsValid(AttackPlayerState) && AttackPlayerState != VictimPlayerState)
	{
		AttackPlayerState->AddToScore(1.f);
		ABlasterGameState* BlasterGameState = GetGameState<ABlasterGameState>();
		if (IsValid(BlasterGameState))
		{
			BlasterGameState->UpdateTopScore(AttackPlayerState);
		}
	}

	// 死亡数：只要拿得到被击杀者的 PlayerState 就必须加，自杀/环境伤害同样计入
	if (IsValid(VictimPlayerState))
	{
		VictimPlayerState->AddToDefeat(1);
	}
	if (IsValid(ElimActor))
	{
		ElimActor->Elim(false);
	}
	
	for ( FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ABlasterPlayerController* BlasterPlayerController = Cast<ABlasterPlayerController>(*It);
		if (IsValid(BlasterPlayerController) && IsValid(VictimPlayerState) && IsValid(AttackPlayerState))
		{
			BlasterPlayerController->Client_ShowElimAnnouncement(AttackPlayerState,VictimPlayerState);
		}
	}
}

void ABlasterGameModeBase::RequestRespawn(ACharacter* Character, AController* Controller)
{
	if (IsValid(Character))
	{
		Character->Reset();
		Character->Destroy();
	}
	if (IsValid(Controller))
	{
		TArray<AActor*> PlayerStarts;
		UGameplayStatics::GetAllActorsOfClass(this, APlayerStart::StaticClass(), PlayerStarts);
		if (PlayerStarts.IsEmpty())
		{
			RestartPlayer(Controller);
			return;
		}
		int32 Selection = FMath::RandRange(0, PlayerStarts.Num() - 1);
		RestartPlayerAtPlayerStart(Controller, PlayerStarts[Selection]);
	}
}
