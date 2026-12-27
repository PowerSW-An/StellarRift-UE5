// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "BlasterGameModeBase.generated.h"

class ABlasterGameState;

namespace MatchState
{
	extern BLASTER_API const FName Cooldown;
}

class ABlasterCharacter;
class ABlasterPlayerController;
class ABlasterPlayerState;
/**
 * 
 */
UCLASS()
class BLASTER_API ABlasterGameModeBase : public AGameMode
{
	GENERATED_BODY()

protected:
	ABlasterGameModeBase();
	virtual void BeginPlay() override;
	virtual void OnMatchStateSet() override;
	
	bool bIsTeamMatch = false;

public:
	virtual void PlayerEliminated(ABlasterCharacter* ElimActor, ABlasterPlayerController* ElimPlayerController,
	                              ABlasterPlayerController* AttackController);
	virtual void RequestRespawn(ACharacter* Character, AController* Controller);

	virtual void Tick(float DeltaSeconds) override;
	
	virtual float CalculateDamage(const ABlasterCharacter* AttackActor, const ABlasterCharacter* VictimActor,float BaseDamage);

private:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(AllowPrivateAccess = true))
	float WarmupTime = 10.f;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess = true))
	float MatchTime = 120.f;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(AllowPrivateAccess = true))
	float CooldownTime = 10.f;

	float LevelStartTime;
	float CountdownTime;
	

	
	
public:
	FORCEINLINE float GetWarmupTime() const { return WarmupTime; }
	FORCEINLINE float GetMatchTime() const { return MatchTime; }
	FORCEINLINE float GetLevelStartTime() const { return LevelStartTime; }
	FORCEINLINE float GetCooldownTime() const { return CooldownTime; }
	FORCEINLINE float GetCountdownTime() const { return CountdownTime; }
	
	
	void PlayLeftGame(ABlasterPlayerState* LeftPlayerState) const;
};
