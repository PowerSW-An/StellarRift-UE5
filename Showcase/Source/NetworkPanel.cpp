#include "NetworkPanel.h"

#if !UE_BUILD_SHIPPING
#include "Character/BlasterCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Weapon/WeaponBase.h"

// Same process-wide smoothed value as the engine's stat fps overlay.
extern ENGINE_API float GAverageFPS;

namespace StellarRift::NetworkPanel
{
	static TAutoConsoleVariable<int32> CVarNetPanel(
		TEXT("sr.NetPanel"), 0,
		TEXT("Stellar Rift network and combat HUD. 0: off, 1: on. Ctrl+K toggles all views in this process."));

	static const TCHAR* ModeLabel(ENetMode Mode)
	{
		switch (Mode)
		{
		case NM_Standalone: return TEXT("Standalone");
		case NM_ListenServer: return TEXT("Listen host");
		case NM_DedicatedServer: return TEXT("Dedicated");
		case NM_Client: return TEXT("Client");
		default: return TEXT("N/A");
		}
	}

	static const TCHAR* RoleLabel(ENetRole Role)
	{
		switch (Role)
		{
		case ROLE_Authority: return TEXT("Authority");
		case ROLE_AutonomousProxy: return TEXT("Autonomous");
		case ROLE_SimulatedProxy: return TEXT("Simulated");
		case ROLE_None: return TEXT("None");
		default: return TEXT("N/A");
		}
	}

	template<typename T>
	static FString EnumLabel(T Value)
	{
		FString Label = StaticEnum<T>()->GetNameStringByValue(static_cast<int64>(Value));
		int32 PrefixEnd;
		if (Label.FindChar(TEXT('_'), PrefixEnd)) Label = Label.Mid(PrefixEnd + 1);
		return Label.IsEmpty() || Label == TEXT("MAX") ? FString(TEXT("N/A")) : Label;
	}

	void Draw(AHUD& Hud, UCanvas* Canvas)
	{
		APlayerController* PC = Hud.GetOwningPlayerController();
		if (!IsValid(PC) || !PC->IsLocalController()) return;

		// Poll only: no action bindings, input consumption or focus changes.
		static uint64 LastToggleFrame = MAX_uint64;
		if (LastToggleFrame != GFrameCounter && PC->WasInputKeyJustPressed(EKeys::K) &&
			(PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl)))
		{
			LastToggleFrame = GFrameCounter;
			CVarNetPanel->Set(CVarNetPanel.GetValueOnGameThread() == 0 ? 1 : 0, ECVF_SetByConsole);
		}
		if (CVarNetPanel.GetValueOnGameThread() == 0 || !IsValid(Canvas) || !GEngine) return;

		UFont* Font = GEngine->GetMediumFont();
		if (!IsValid(Font) || Canvas->ClipX < 320.f || Canvas->ClipY < 220.f) return;

		const UWorld* World = PC->GetWorld();
		const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
		const APlayerState* PS = PC->GetPlayerState<APlayerState>();
		const ENetMode Mode = PC->GetNetMode();
		const UNetConnection* Connection = Mode == NM_Client ? PC->GetNetConnection() : nullptr;
		const float PingMs = IsValid(Connection) && IsValid(PS) ? PS->GetPingInMilliseconds() : 0.f;
		const ABlasterCharacter* Pawn = Cast<ABlasterCharacter>(PC->GetPawn());
		const AWeaponBase* Weapon = IsValid(Pawn) ? Pawn->GetEquippedWeapon() : nullptr;

		// UE reports ratios for the previous stats period, not percentages or simulation settings.
		FString LossIn = TEXT("N/A"), LossOut = TEXT("N/A");
		if (IsValid(Connection))
		{
			if (Connection->InPacketsPerSecond > 0)
				LossIn = FString::Printf(TEXT("%.1f%%"), 100.f * Connection->GetInLossPercentage().GetLossPercentage());
			if (Connection->OutPacketsPerSecond > 0)
				LossOut = FString::Printf(TEXT("%.1f%%"), 100.f * Connection->GetOutLossPercentage().GetLossPercentage());
		}

		struct FRow { const TCHAR* Label; FString Value; };
		const FRow Rows[] = {
			{TEXT("NET / COMBAT"), TEXT("CTRL + K")},
			{TEXT("Net mode"), ModeLabel(Mode)},
			{TEXT("Player states"), IsValid(GS) ? FString::FromInt(GS->PlayerArray.Num()) : TEXT("N/A")},
			{TEXT("Pawn local"), IsValid(Pawn) ? RoleLabel(Pawn->GetLocalRole()) : TEXT("N/A")},
			{TEXT("Pawn remote"), IsValid(Pawn) ? RoleLabel(Pawn->GetRemoteRole()) : TEXT("N/A")},
			{TEXT("PS ping"), PingMs > 0.f ? FString::Printf(TEXT("%.1f ms"), PingMs) : TEXT("N/A")},
			{TEXT("Loss in / out"), LossIn + TEXT(" / ") + LossOut},
			{TEXT("Engine FPS"), GAverageFPS > 0.f ? FString::Printf(TEXT("%.1f"), GAverageFPS) : TEXT("N/A")},
			{TEXT("HP / shield"), IsValid(Pawn) ? FString::Printf(TEXT("%.1f / %.1f"), Pawn->GetCurrentHealth(), Pawn->GetCurrentShield()) : TEXT("N/A")},
			{TEXT("Combat"), IsValid(Pawn) ? EnumLabel(Pawn->GetCombatState()) : TEXT("N/A")},
			{TEXT("Weapon"), IsValid(Weapon) ? EnumLabel(Weapon->GetWeaponType()) : TEXT("N/A")},
			{TEXT("Ammo / cap"), IsValid(Weapon) ? FString::Printf(TEXT("%d / %d"), Weapon->GetAmmoAmount(), Weapon->GetMagCapacity()) : TEXT("N/A")},
			{TEXT("SSR config"), IsValid(Weapon) ? (Weapon->GetUseServerRewind() ? TEXT("ON") : TEXT("OFF")) : TEXT("N/A")}
		};

		// Fit both columns to the local canvas, retaining space around the reticle in split-screen.
		constexpr float Margin = 12.f, Pad = 10.f, Gap = 16.f;
		constexpr int32 Count = UE_ARRAY_COUNT(Rows);
		const float Width = FMath::Min(328.f, Canvas->ClipX * 0.45f - Margin);
		const float Height = FMath::Min(Count * 21.f + 2.f * Pad, Canvas->ClipY - 2.f * Margin);
		const float Step = (Height - 2.f * Pad) / Count;
		const float Column = (Width - 2.f * Pad - Gap) * 0.5f;
		const FLinearColor Accent(0.05f, 0.75f, 0.64f);
		const FLinearColor Muted(0.46f, 0.62f, 0.78f);
		Hud.DrawRect(FLinearColor(0.005f, 0.012f, 0.028f, 0.87f), Margin, Margin, Width, Height);
		Hud.DrawRect(Accent, Margin, Margin, Width, 2.f);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const auto DrawCell = [&](const FString& Text, bool bValue)
			{
				float W = 0.f, H = 0.f;
				Hud.GetTextSize(Text, W, H, Font);
				if (W <= 0.f || H <= 0.f) return;
				const float Scale = FMath::Min3(1.f, Column / W, (Step - 2.f) / H);
				const float X = Margin + (bValue ? Width - Pad - W * Scale : Pad);
				const float Y = Margin + Pad + Index * Step + (Step - H * Scale) * 0.5f;
				Hud.DrawText(Text, Index == 0 ? Accent : (bValue ? FLinearColor::White : Muted), X, Y, Font, Scale);
			};
			DrawCell(Rows[Index].Label, false);
			DrawCell(Rows[Index].Value, true);
		}
	}
}
#endif
