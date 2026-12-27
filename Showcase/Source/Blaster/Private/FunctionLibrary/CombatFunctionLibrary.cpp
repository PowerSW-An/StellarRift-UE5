// Fill out your copyright notice in the Description page of Project Settings.


#include "FunctionLibrary/CombatFunctionLibrary.h"

#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"
#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"

// Registered eagerly so the capture harness can set it before the first shot.
static TAutoConsoleVariable<int32> CVarDemoPingMs(
	TEXT("sr.DemoPingMs"), 0,
	TEXT("Demo-only simulated one-way RTT in ms (0 = use the real PlayerState ping)."),
	ECVF_Default);
#endif

int32 UCombatFunctionLibrary::DeriveShotgunSeed(const uint32 InPlayerId, const uint32 InShotIndex)
{
	uint32 H = InPlayerId * 0x9E3779B1u;
	H ^= (InShotIndex + 0x85EBCA77u + (H << 6) + (H >> 2));
	H ^= (H >> 15);
	H *= 0x2545F491u;
	H ^= (H >> 13);
	return static_cast<int32>(H);
}

float UCombatFunctionLibrary::GetOWTTTime(const ACharacter* InCharacter)
{
	float OWTT = 0.f;
#if !UE_BUILD_SHIPPING
	// Demo-only simulated one-way latency. 0 = use the real PlayerState ping. The rewind math
	// (history lookup, interpolation, box intersection) is untouched; only the input latency is
	// simulated so a local loopback capture can reproduce a remote RTT.
	if (CVarDemoPingMs.GetValueOnGameThread() > 0)
	{
		OWTT = CVarDemoPingMs.GetValueOnGameThread() / 2000.f;
	}
	else
#endif
	if (const APlayerState* PlayState = InCharacter->GetPlayerState())
	{
		OWTT = PlayState->GetPingInMilliseconds() / 2000.f;
	}
	OWTT = FMath::Clamp(OWTT, 0.02f, 0.6f);
	return OWTT;
}
