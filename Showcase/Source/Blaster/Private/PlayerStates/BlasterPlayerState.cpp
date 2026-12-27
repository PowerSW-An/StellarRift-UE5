// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerStates/BlasterPlayerState.h"

#include "Character/BlasterCharacter.h"
#include "Net/UnrealNetwork.h"
#include "PlayerController/BlasterPlayerController.h"



// 统一解析"这次 HUD 该刷到哪个 Controller 上"
// 关键点：判断缓存是否失效必须用 IsValid()，不能用 == nullptr。
// 角色重生时 RequestRespawn 会 Destroy 旧 Pawn，此时缓存的 Character 指针在 GC 之前仍然非空，
// 但 IsValid() 已经为 false；如果用 == nullptr 判断就永远不会重新取，HUD 从此不再更新（偶发现象的来源）。
ABlasterPlayerController* ABlasterPlayerState::GetOwningBlasterController()
{
	if (!IsValid(Character))
	{
		Character = Cast<ABlasterCharacter>(GetPawn());
	}

	if (IsValid(Character) && !IsValid(Controller))
	{
		Controller = Cast<ABlasterPlayerController>(Character->GetController());
	}

	// 兜底：本地玩家的 PlayerState 一定能拿到自己的 PlayerController
	if (!IsValid(Controller))
	{
		Controller = Cast<ABlasterPlayerController>(GetPlayerController());
	}

	return Controller;
}

void ABlasterPlayerState::OnRep_Score()
{
	Super::OnRep_Score();

	// 注意：这里原本还要求 Character 有效，但 APawn 的 SetPlayerState 还没跑完时 GetPawn() 可能是空的，
	// 那一刻的 HUD 更新会被丢掉且不会重试。交给 GetOwningBlasterController() 统一兜底。
	if (ABlasterPlayerController* PC = GetOwningBlasterController())
	{
		PC->SetHUDScore(GetScore());
	}
}

void ABlasterPlayerState::AddToScore(float ScoreAmount)
{
	SetScore(GetScore() + ScoreAmount);
	if (ABlasterPlayerController* PC = GetOwningBlasterController())
	{
		PC->SetHUDScore(GetScore());
	}
}

void ABlasterPlayerState::AddToDefeat(int32 DefeatAmount)
{
	Defeat += DefeatAmount;
	if (ABlasterPlayerController* PC = GetOwningBlasterController())
	{
		PC->SetHUDDefeats(Defeat);
	}
}

void ABlasterPlayerState::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABlasterPlayerState, Defeat);
	DOREPLIFETIME(ABlasterPlayerState,TeamType);
}

void ABlasterPlayerState::OnRep_Defeat()
{
	if (ABlasterPlayerController* PC = GetOwningBlasterController())
	{
		PC->SetHUDDefeats(Defeat);
	}
}

void ABlasterPlayerState::OnRep_TeamType()
{
	ABlasterCharacter* BlasterCharacter = Cast<ABlasterCharacter>(GetPawn());
	if (IsValid(BlasterCharacter))
	{
		BlasterCharacter->SetTeamColor(TeamType);
	}
}


void ABlasterPlayerState::SetTeamType(ETeamType InTeamType)
{
	TeamType = InTeamType;
	ABlasterCharacter* BlasterCharacter = Cast<ABlasterCharacter>(GetPawn());
	if (IsValid(BlasterCharacter))
	{
		BlasterCharacter->SetTeamColor(InTeamType);
	}
}
