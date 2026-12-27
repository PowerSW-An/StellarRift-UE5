#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "ActorComponent/LagCompensationComponent.h"

class APlayerController;
class UCanvas;

// Owned only by the local host pawn. No actor references are retained in a shot.
class FSRRewindDebug final
{
public:
	static ABlasterCharacter* LocalHost(UWorld* World);
	static TSharedRef<FSRRewindDebug> Create(UWorld* World);
	~FSRRewindDebug();

	bool BeginShot(const ABlasterCharacter* Shooter, const FVector& Start, const FVector& Aim, float QueryTime);
	void Observe(const FFramePackage& Frame, const TDoubleLinkedList<FFramePackage>& History,
	             const FServerSideRewindResult* ConfirmedHit = nullptr);
	bool BeginTrail(const TArray<FVector>& TrailLocations, const TArray<float>& TrailTimes,
	                float BackTime, float Radius, float Now, const ABlasterCharacter* Shooter);
	void PublishTrailHit(int32 Segment, float QueryTime, const TArray<FFramePackage>& SegmentFrames,
	                     const FFramePackage& HitFrame, const TDoubleLinkedList<FFramePackage>& History,
	                     const FVector& HitPoint, bool bHead);
	void DrawGeometry() const;

private:
	void DrawReadout(UCanvas* Canvas, APlayerController*) const;
	TWeakObjectPtr<UWorld> HostWorld;
	FDelegateHandle DrawHandle;

	struct FShot
	{
		FFramePackage Older, Younger, Resolved;
		FVector Start = FVector::ZeroVector;
		FVector End = FVector::ZeroVector;
		float Now = 0.f;
		float Query = 0.f;
		bool bLocal = false;
		bool bHit = false;
		bool bHead = false;
	};
	TOptional<FShot> Last;

	struct FTrailShot
	{
		TArray<FVector> Trail;
		TArray<float> Times;
		TArray<FFramePackage> SegmentFrames;
		FFramePackage HitPose, Older, Younger;
		FVector HitPoint = FVector::ZeroVector;
		float Now = 0.f;
		float Back = 0.f;
		float Radius = 0.f;
		float QueryTime = 0.f;
		int32 HitSegment = INDEX_NONE;
		bool bHit = false;
		bool bHead = false;
		bool bLocal = false;
	};
	TOptional<FTrailShot> LastTrail;
};
#endif
