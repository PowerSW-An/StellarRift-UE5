// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blaster/BlasterType.h"
#include "GameFramework/PlayerState.h"
#include "BlasterPlayerState.generated.h"

class ABlasterPlayerController;
class ABlasterCharacter;
/**
 * 
 */
UCLASS()
class BLASTER_API ABlasterPlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	virtual void OnRep_Score() override;
	virtual void AddToScore(float ScoreAmount);
	virtual void AddToDefeat(int32 DefeatAmount);
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;

	FORCEINLINE int32 GetDefeats() const { return Defeat; }

	FORCEINLINE ETeamType GetTeamType() const { return TeamType; }
	void SetTeamType(ETeamType InTeamType);
private:
	// 统一解析"该把 HUD 刷给谁"，避免每个 OnRep 各写一套缓存逻辑
	ABlasterPlayerController* GetOwningBlasterController();

	UPROPERTY()
	ABlasterCharacter* Character;
	UPROPERTY()
	ABlasterPlayerController* Controller;

	UPROPERTY(ReplicatedUsing=OnRep_Defeat)
	int32 Defeat = 0;


	UFUNCTION()
	void OnRep_Defeat();
	
	UPROPERTY(ReplicatedUsing=OnRep_TeamType)
	ETeamType TeamType = ETeamType::ET_None;
	
	UFUNCTION()
	void OnRep_TeamType();
	
};
