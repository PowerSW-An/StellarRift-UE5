#include "TechnicalShowcase/RewindDebug.h"

#if !UE_BUILD_SHIPPING
#include "Character/BlasterCharacter.h"
#include "Debug/DebugDrawService.h"
#include "DrawDebugHelpers.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "SceneView.h"
#include "Weapon/WeaponBase.h"

namespace SRRewind
{
	static TAutoConsoleVariable<int32> Enabled(TEXT("sr.Rewind"), 0,
		TEXT("1: show the last server HitScan rewind query on the host. 0: clear."), ECVF_Cheat);
	static TAutoConsoleVariable<int32> Freeze(TEXT("sr.RewindFreeze"), 0,
		TEXT("1: hold the displayed snapshot. 0: follow new queries. Does not pause gameplay."), ECVF_Cheat);

	static void DrawPose(UWorld* World, const FFramePackage& Pose, FColor Color, float Thickness)
	{
		for (const auto& Pair : Pose.HitBoxInfo)
		{
			const FBoxInformation& Box = Pair.Value;
			DrawDebugBox(World, Box.Location, Box.BoxExtent, Box.Rotation.Quaternion(), Color, false, 0.f, 0, Thickness);
		}
	}
}

ABlasterCharacter* FSRRewindDebug::LocalHost(UWorld* World)
{
	if (SRRewind::Enabled.GetValueOnGameThread() != 1 || !IsValid(World)) return nullptr;
	const ENetMode Mode = World->GetNetMode();
	if (Mode != NM_ListenServer && Mode != NM_Standalone) return nullptr;
	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	if (!IsValid(PC) || !PC->IsLocalPlayerController()) return nullptr;
	ABlasterCharacter* Pawn = Cast<ABlasterCharacter>(PC->GetPawn());
	return IsValid(Pawn) && Pawn->HasAuthority() ? Pawn : nullptr;
}

TSharedRef<FSRRewindDebug> FSRRewindDebug::Create(UWorld* World)
{
	TSharedRef<FSRRewindDebug> Display = MakeShared<FSRRewindDebug>();
	Display->HostWorld = World;
	Display->DrawHandle = UDebugDrawService::Register(TEXT("Game"),
		FDebugDrawDelegate::CreateSP(Display, &FSRRewindDebug::DrawReadout));
	return Display;
}

FSRRewindDebug::~FSRRewindDebug()
{
	if (DrawHandle.IsValid()) UDebugDrawService::Unregister(DrawHandle);
}

bool FSRRewindDebug::BeginShot(const ABlasterCharacter* Shooter, const FVector& Start, const FVector& Aim,
                              float QueryTime)
{
	UWorld* World = HostWorld.Get();
	if (!World || !IsValid(Shooter) || SRRewind::Freeze.GetValueOnGameThread() != 0) return false;
	// Projectile weapons also enter ServerFireSideCheck. Never label those queries as HitScan.
	const AWeaponBase* Weapon = Shooter->GetEquippedWeapon();
	if (!IsValid(Weapon) || Weapon->GetFireType() != EFireType::EFT_HitScan) return false;
	LastTrail.Reset();
	FShot& Shot = Last.Emplace();
	Shot.Start = Start;
	Shot.End = Start + TRACE_LENGTH * (Aim - Start).GetSafeNormal();
	Shot.Now = World->GetTimeSeconds();
	Shot.Query = QueryTime;
	Shot.bLocal = Shooter->IsLocallyControlled();
	return true;
}

void FSRRewindDebug::Observe(const FFramePackage& Frame, const TDoubleLinkedList<FFramePackage>& History,
                            const FServerSideRewindResult* ConfirmedHit)
{
	FShot& Shot = Last.GetValue();
	// On a miss retain the first valid sample as context, never as a claimed hit.
	if (!ConfirmedHit && Shot.Resolved.IsValid()) return;
	if (ConfirmedHit)
	{
		Shot.bHit = true;
		Shot.bHead = ConfirmedHit->HitHead;
		Shot.End = ConfirmedHit->HitPoint;
	}
	// Copy the actual evaluated pose. Adjacent frames are for illustration only.
	Shot.Resolved = Frame;
	Shot.Older = FFramePackage{};
	Shot.Younger = FFramePackage{};
	for (auto* Node = History.GetHead(); Node; Node = Node->GetNextNode())
	{
		if (Node->GetValue().Time > Shot.Query) continue;
		if (Node->GetValue().Time < Shot.Query && Node->GetPrevNode())
		{
			Shot.Older = Node->GetValue();
			Shot.Younger = Node->GetPrevNode()->GetValue();
		}
		break;
	}
}

bool FSRRewindDebug::BeginTrail(const TArray<FVector>& TrailLocations, const TArray<float>& TrailTimes,
                                float BackTime, float Radius, float Now, const ABlasterCharacter* Shooter)
{
	UWorld* World = HostWorld.Get();
	if (!World || !IsValid(Shooter) || SRRewind::Freeze.GetValueOnGameThread() != 0) return false;
	if (TrailTimes.Num() < 2 || TrailTimes.Num() != TrailLocations.Num()) return false;
	Last.Reset();
	FTrailShot& Trail = LastTrail.Emplace();
	Trail.Trail = TrailLocations;
	Trail.Times = TrailTimes;
	Trail.Now = Now;
	Trail.Back = BackTime;
	Trail.Radius = Radius;
	Trail.bLocal = Shooter->IsLocallyControlled();
	return true;
}

void FSRRewindDebug::PublishTrailHit(int32 Segment, float QueryTime, const TArray<FFramePackage>& SegmentFrames,
                                     const FFramePackage& HitFrame, const TDoubleLinkedList<FFramePackage>& History,
                                     const FVector& HitPoint, bool bHead)
{
	if (!LastTrail.IsSet()) return;
	FTrailShot& Trail = LastTrail.GetValue();
	Trail.SegmentFrames = SegmentFrames;
	Trail.HitPose = HitFrame;
	Trail.HitPoint = HitPoint;
	Trail.bHit = true;
	Trail.bHead = bHead;
	Trail.HitSegment = Segment;
	Trail.QueryTime = QueryTime;
	Trail.Older = FFramePackage{};
	Trail.Younger = FFramePackage{};
	for (auto* Node = History.GetHead(); Node; Node = Node->GetNextNode())
	{
		if (Node->GetValue().Time > QueryTime) continue;
		if (Node->GetValue().Time < QueryTime && Node->GetPrevNode())
		{
			Trail.Older = Node->GetValue();
			Trail.Younger = Node->GetPrevNode()->GetValue();
		}
		break;
	}
	UE_LOG(LogTemp, Display, TEXT("SRTRAILHIT seg=%d query=%.4f points=%d frames=%d local=%d"),
	       Segment, QueryTime, Trail.Trail.Num(), Trail.SegmentFrames.Num(), int32(Trail.bLocal));
}

void FSRRewindDebug::DrawGeometry() const
{
	UWorld* World = HostWorld.Get();
	if (!World) return;
	if (LastTrail.IsSet())
	{
		const FTrailShot& Trail = LastTrail.GetValue();
		if (!Trail.bHit) return;
		const FColor TrailColor(255, 80, 230);
		for (int32 i = 0; i + 1 < Trail.Trail.Num(); ++i)
		{
			DrawDebugLine(World, Trail.Trail[i], Trail.Trail[i + 1], TrailColor, false, 0.f, 0, 2.2f);
		}
		for (int32 i = 0; i < Trail.Trail.Num(); ++i)
		{
			DrawDebugPoint(World, Trail.Trail[i], 7.f, FColor(255, 190, 250), false, 0.f);
		}
		for (int32 i = 0; i < Trail.SegmentFrames.Num(); ++i)
		{
			if (i == Trail.HitSegment || !Trail.SegmentFrames[i].IsValid()) continue;
			SRRewind::DrawPose(World, Trail.SegmentFrames[i], FColor(70, 175, 220), 0.35f);
		}
		SRRewind::DrawPose(World, Trail.Older, FColor::Yellow, 0.5f);
		SRRewind::DrawPose(World, Trail.Younger, FColor::Orange, 0.5f);
		SRRewind::DrawPose(World, Trail.HitPose, FColor::Cyan, 1.5f);
		DrawDebugPoint(World, Trail.HitPoint, 16.f, FColor::Red, false, 0.f);
		return;
	}
	if (!Last.IsSet()) return;
	const FShot& Shot = Last.GetValue();
	// Zero lifetime: redraw one snapshot per host tick; never flush other tools' lines.
	SRRewind::DrawPose(World, Shot.Older, FColor::Yellow, 0.4f);
	SRRewind::DrawPose(World, Shot.Younger, FColor::Orange, 0.4f);
	SRRewind::DrawPose(World, Shot.Resolved, FColor::Cyan, 1.2f);
	DrawDebugLine(World, Shot.Start, Shot.End, FColor::White, false, 0.f, 0, 1.5f);
	if (Shot.bHit) DrawDebugPoint(World, Shot.End, 14.f, FColor::Red, false, 0.f);
}

void FSRRewindDebug::DrawReadout(UCanvas* Canvas, APlayerController*) const
{
	UWorld* World = HostWorld.Get();
	// The debug delegate is process-wide and passes a null controller in UE 5.6.
	if (!World || !World->Scene || !Canvas || !Canvas->SceneView || !Canvas->SceneView->Family ||
		Canvas->SceneView->Family->Scene != World->Scene || !GEngine || !LocalHost(World)) return;
	const bool bFrozen = SRRewind::Freeze.GetValueOnGameThread() != 0;
	// Reserve the upper left for the optional 293-pixel network panel.
	float Y = FMath::Min(320.f, FMath::Max(0.f, Canvas->SizeY - 132.f));
	const auto Line = [&](const FString& Text, FLinearColor Color)
	{
		Canvas->K2_DrawText(GEngine->GetSmallFont(), Text, FVector2D(18.f, Y), FVector2D(1.f, 1.f),
		                    Color, 0.f, FLinearColor::Black, FVector2D(1.f, 1.f), false, false, true);
		Y += 19.f;
	};
	const FLinearColor Cyan(0.12f, 0.92f, 1.f);
	if (LastTrail.IsSet())
	{
		const FTrailShot& Trail = LastTrail.GetValue();
		Line(bFrozen ? TEXT("SR / PROJECTILE BALLISTIC SSR  [FROZEN]") : TEXT("SR / PROJECTILE BALLISTIC SSR  [LAST HIT]"), Cyan);
		if (!Trail.bHit)
		{
			Line(TEXT("N/A - waiting for a projectile trail hit"), FLinearColor::White);
			return;
		}
		Line(FString::Printf(TEXT("%s shooter  |  %s"), Trail.bLocal ? TEXT("Local") : TEXT("Remote"),
		     Trail.bHead ? TEXT("HEAD HIT") : TEXT("BODY HIT")), FLinearColor(1.f, 0.2f, 0.2f));
		Line(FString::Printf(TEXT("Trajectory %d samples / %d segments  |  radius %.1f cm"),
		     Trail.Trail.Num(), FMath::Max(0, Trail.Trail.Num() - 1), Trail.Radius), FLinearColor::White);
		Line(FString::Printf(TEXT("Hit segment #%d   Query %.4f s   Back %.1f ms"),
		     Trail.HitSegment, Trail.QueryTime, Trail.Back * 1000.f), FLinearColor::White);
		Line(FString::Printf(TEXT("Hit pose %.4f s (cyan)   %d evaluated poses"),
		     Trail.HitPose.Time, Trail.SegmentFrames.Num()), Cyan);
		const float Span = Trail.Younger.Time - Trail.Older.Time;
		if (Span > 0.f)
		{
			Line(FString::Printf(TEXT("Older %.4f s (yellow)   Younger %.4f s (orange)"),
			     Trail.Older.Time, Trail.Younger.Time), FLinearColor::Yellow);
			Line(FString::Printf(TEXT("Alpha %.3f   |   query = segment time - Back"), (Trail.QueryTime - Trail.Older.Time) / Span), Cyan);
		}
		else
		{
			Line(TEXT("Bracket / alpha: N/A - exact or latest frame"), FLinearColor::White);
		}
		Line(TEXT("Magenta polyline: server-recorded projectile positions"), FLinearColor(1.f, 0.55f, 0.9f));
		return;
	}
	Line(bFrozen ? TEXT("SR / HITSCAN SSR  [FROZEN]") : TEXT("SR / HITSCAN SSR  [LAST QUERY]"), Cyan);
	if (!Last.IsSet())
	{
		Line(TEXT("N/A - waiting for a rewind query"), FLinearColor::White);
		return;
	}
	const FShot& Shot = Last.GetValue();
	const TCHAR* Result = !Shot.bHit ? TEXT("MISS") : Shot.bHead ? TEXT("HEAD HIT") : TEXT("BODY HIT");
	Line(FString::Printf(TEXT("%s shooter  |  %s"), Shot.bLocal ? TEXT("Local") : TEXT("Remote"), Result),
	     Shot.bHit ? FLinearColor(1.f, 0.2f, 0.2f) : FLinearColor::White);
	Line(FString::Printf(TEXT("Server %.4f s   Query %.4f s   Back %.1f ms"),
	     Shot.Now, Shot.Query, (Shot.Now - Shot.Query) * 1000.f), FLinearColor::White);
	if (!Shot.Resolved.IsValid())
	{
		Line(TEXT("Pose / bracket / alpha: N/A - no valid sample"), FLinearColor::Yellow);
		return;
	}
	Line(FString::Printf(TEXT("%s  |  Pose %.4f s (cyan)"),
	     Shot.bHit ? TEXT("Hit target") : TEXT("First valid candidate"), Shot.Resolved.Time), Cyan);
	const float Span = Shot.Younger.Time - Shot.Older.Time;
	if (Span > 0.f)
	{
		Line(FString::Printf(TEXT("Older %.4f s (yellow)   Younger %.4f s (orange)"),
		     Shot.Older.Time, Shot.Younger.Time), FLinearColor::Yellow);
		Line(FString::Printf(TEXT("Alpha %.3f"), (Shot.Query - Shot.Older.Time) / Span), Cyan);
	}
	else
	{
		Line(TEXT("Bracket / alpha: N/A - exact or latest frame"), FLinearColor::White);
	}
}
#endif
