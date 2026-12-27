// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blaster/BlasterType.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CombatFunctionLibrary.generated.h"

/**
 * 
 */
UCLASS()
class BLASTER_API UCombatFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
	
public:
	/**根据playerId生成霰弹枪的随机种子*/
	static int32 DeriveShotgunSeed(const uint32 InPlayerId, const uint32 InShotIndex);
	static float GetOWTTTime(const ACharacter* InCharacter);
	
};
