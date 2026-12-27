// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BlasterGameModeBase.h"
#include "Blaster/BlasterType.h"
#include "TeamGameMode.generated.h"

class ATeamPlayerStart;
class APlayerStart;
/**
 * 
 */
UCLASS()
class BLASTER_API ATeamGameMode : public ABlasterGameModeBase
{
	GENERATED_BODY()
public:
	ATeamGameMode();
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual float CalculateDamage(const ABlasterCharacter* AttackActor, const ABlasterCharacter* VictimActor, float BaseDamage) override;
	virtual void InitSeamlessTravelPlayer(AController* NewController) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void RequestRespawn(ACharacter* Character, AController* Controller) override;
	virtual void PlayerEliminated(ABlasterCharacter* ElimActor, ABlasterPlayerController* ElimPlayerController, ABlasterPlayerController* AttackController) override;
	virtual void CalculateTeamScore(const ETeamType& AttackerTeam) const;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	
protected:	
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = L"") override;
	virtual void HandleMatchHasStarted() override;
	bool IsStartFree(const APlayerStart* Start,float Radius, float HalfHeight) const;
	void GetSpawnCapsuleSize(AController* Player, float& OutRadius, float& OutHalfHeight);
	
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly)
	TSubclassOf<ABlasterCharacter> BlueTeamCharacterClass;
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly)
	TSubclassOf<ABlasterCharacter> RedTeamCharacterClass;
	
private:
	void AddTeam(ABlasterPlayerState* InPlayer) const;
	void RemoveTeam(ABlasterPlayerState* InPlayer) const;
	APlayerStart* GetTeamPlayerStart(const ABlasterPlayerState* InPlayer);
	void UpdateTeamScore(const ABlasterPlayerController* ElimPlayerController,
								  const ABlasterPlayerController* AttackController) const;
	
};

