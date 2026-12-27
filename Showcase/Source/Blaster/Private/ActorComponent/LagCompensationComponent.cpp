// Fill out your copyright notice in the Description page of Project Settings.


#include "ActorComponent/LagCompensationComponent.h"

#include "ActorComponent/CombatComponent.h"
#include "Character/BlasterCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameState/BlasterGameState.h"
#include "Kismet/GameplayStatics.h"
#include "PlayerController/BlasterPlayerController.h"
#if !UE_BUILD_SHIPPING
#include "TechnicalShowcase/RewindDebug.h"
#endif

ULagCompensationComponent::ULagCompensationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}


void ULagCompensationComponent::BeginPlay()
{
	Super::BeginPlay();
}


void ULagCompensationComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                              FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bIsRecording)
	{
		SaveTickFramePackage();
	}
#if !UE_BUILD_SHIPPING
	const ABlasterCharacter* Host = FSRRewindDebug::LocalHost(GetWorld());
	if (Host && Host == GetOwner())
	{
		if (!RewindDebug) RewindDebug = FSRRewindDebug::Create(GetWorld());
		RewindDebug->DrawGeometry();
	}
	else if (RewindDebug)
	{
		RewindDebug.Reset();
	}
#endif
}

#if !UE_BUILD_SHIPPING
void ULagCompensationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RewindDebug.Reset();
	Super::EndPlay(EndPlayReason);
}
#endif


bool ULagCompensationComponent::ServerBallisticTrailCheck(const TArray<FVector>& TrailLocations,
                                                          const TArray<float>& TrailTimes, float BackTime, float Radius,
                                                          const AActor* IgnoreActor,
                                                          FServerSideRewindResult& Out)
{
	UWorld* World = GetWorld();
	if (!IsValid(World) || World->GetNetMode() == NM_Client) return false;
	if (TrailTimes.Num() < 2 || TrailLocations.Num() != TrailTimes.Num()) return false;
	ABlasterGameState* GameState = GetWorld()->GetGameState<ABlasterGameState>();
	if (!IsValid(GameState)) return false;
#if !UE_BUILD_SHIPPING
	FSRRewindDebug* TrailCapture = nullptr;
	if (ABlasterCharacter* HostViewer = FSRRewindDebug::LocalHost(World))
	{
		if (ULagCompensationComponent* Viewer = HostViewer->GetLagCompensationComponent(); IsValid(Viewer))
		{
			if (!Viewer->RewindDebug) Viewer->RewindDebug = FSRRewindDebug::Create(World);
			if (Viewer->RewindDebug->BeginTrail(TrailLocations, TrailTimes, BackTime, Radius,
				World->GetTimeSeconds(), Cast<ABlasterCharacter>(IgnoreActor)))
			{
				TrailCapture = Viewer->RewindDebug.Get();
			}
		}
	}
#endif

	TArray<ABlasterCharacter*> AllCharacter;
	GameState->GetAllBlasterCharacter(AllCharacter);
	if (AllCharacter.IsEmpty()) return false;

	FBox TrailBox(ForceInit);
	for (const FVector& Point : TrailLocations)
	{
		TrailBox += Point;
	}
	TrailBox = TrailBox.ExpandBy(Radius);

	const float QueryStartTime = TrailTimes[0] - BackTime;
	const float QueryEndTime = TrailTimes.Last() - BackTime;

	int32 BestSegment = TNumericLimits<int32>::Max();
	float BestDistance = FLT_MAX;

	for (ABlasterCharacter* HitTarget : AllCharacter)
	{
		if (!IsValid(HitTarget) || HitTarget == IgnoreActor) continue;
		if (HitTarget->GetCurrentHealth() <= 0.f) continue;
		if (!IsValid(HitTarget->GetLagCompensationComponent())) continue;
#if !UE_BUILD_SHIPPING
		TArray<FFramePackage> CapturedFrames;
		if (TrailCapture)
		{
			CapturedFrames.SetNum(FMath::Max(0, TrailTimes.Num() - 1));
		}
#endif

		TDoubleLinkedList<FFramePackage>& History = HitTarget->GetLagCompensationComponent()->FrameHistory;
		if (!History.GetHead() || !History.GetTail()) continue;

		//筛选出时间重叠的区间	
		const float OldestTime = History.GetTail()->GetValue().Time;
		const float NewestTime = History.GetHead()->GetValue().Time;
		if (NewestTime < QueryStartTime || OldestTime > QueryEndTime) continue;

		//筛选空间重叠
		const float HalfHeight = HitTarget->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FBox TargetBox(ForceInit);
		TargetBox += History.GetTail()->GetValue().TargetLoc;
		TargetBox += History.GetHead()->GetValue().TargetLoc;
		TargetBox = TargetBox.ExpandBy(HalfHeight + Radius);

		if (!TrailBox.Intersect(TargetBox)) continue;

		//从最老的帧开始，随段推进，单向前进
		TDoubleLinkedList<FFramePackage>::TDoubleLinkedListNode* Older = History.GetTail();
		if (!Older) continue;
		TDoubleLinkedList<FFramePackage>::TDoubleLinkedListNode* Younger = Older->GetPrevNode();

		for (int32 Segment = 0; Segment < TrailTimes.Num() - 1; ++Segment)
		{
			if (Segment > BestSegment) break; //有更早命中就中断
			const float RewindTime = TrailTimes[Segment] - BackTime;

			while (Younger && Younger->GetValue().Time < RewindTime)
			{
				Older = Younger;
				Younger = Younger->GetPrevNode();
			}
			if (!Younger) break;
			if (Older->GetValue().Time > RewindTime) continue; //最老的帧都大于回溯时间，直接跳过

			const FFramePackage Frame = FMath::IsNearlyEqual(Younger->GetValue().Time, RewindTime)
				                            ? Younger->GetValue()
				                            : LerpBetweenFrames(Older->GetValue(), Younger->GetValue(), RewindTime);
			if (!Frame.IsValid()) continue;
#if !UE_BUILD_SHIPPING
			if (TrailCapture && CapturedFrames.IsValidIndex(Segment))
			{
				CapturedFrames[Segment] = Frame;
			}
#endif
			
			//跟每帧的hitbox碰撞
			for (const TPair<FName, FBoxInformation>&Pair:Frame.HitBoxInfo)
			{
				FBoxInformation Box = Pair.Value;
				Box.BoxExtent += FVector(Radius);

				FBoxHitResult BoxHit;
				ServerFireSideCheckHitActorBox(Box, TrailLocations[Segment], TrailLocations[Segment + 1], BoxHit);
				if (!BoxHit.HitConfirm) continue;
				if (Segment == BestSegment && BoxHit.HitDistance >= BestDistance) continue;

				BestSegment = Segment;
				BestDistance = BoxHit.HitDistance;
				Out.HitConfirm = true;
				Out.HitActor = HitTarget;
				Out.HitDistance = BoxHit.HitDistance;
				Out.HitPoint = BoxHit.HitPoint;
				Out.HitHead = (Pair.Key == FName("head"));
#if !UE_BUILD_SHIPPING
				if (TrailCapture)
				{
					TrailCapture->PublishTrailHit(Segment, RewindTime, CapturedFrames, Frame, History,
						BoxHit.HitPoint, Out.HitHead);
				}
#endif
			}
		}
	}
	// if (Out.HitConfirm)
	// {
	// 	DrawDebugSphere(World,Out.HitPoint,Radius,Radius,FColor::Orange,true);
	// }
	return Out.HitConfirm;
}

void ULagCompensationComponent::SaveTickFramePackage()
{
	Character = Character == nullptr ? Cast<ABlasterCharacter>(GetOwner()) : Character;
	if (IsValid(Character) && Character->HasAuthority())
	{
		if (FrameHistory.Num() <= 1)
		{
			FFramePackage ThisFramePackage;
			SaveFramePackage(ThisFramePackage);
			FrameHistory.AddHead(ThisFramePackage);
		}
		else
		{
			float HistoryTime = FrameHistory.GetHead()->GetValue().Time - FrameHistory.GetTail()->GetValue().Time;
			while (HistoryTime > MaxRecordTime && FrameHistory.Num() > 1)
			{
				FrameHistory.RemoveNode(FrameHistory.GetTail());
				HistoryTime = FrameHistory.GetHead()->GetValue().Time - FrameHistory.GetTail()->GetValue().Time;
			}
			FFramePackage ThisFramePackage;
			SaveFramePackage(ThisFramePackage);
			// ShowFramePackage(ThisFramePackage, FColor::Red);
			FrameHistory.AddHead(ThisFramePackage);
		}
	}
}

void ULagCompensationComponent::SaveFramePackage(FFramePackage& OutFramePackage)
{
	Character = Character == nullptr ? Cast<ABlasterCharacter>(GetOwner()) : Character;
	OutFramePackage.Time = GetWorld()->GetTimeSeconds();
	OutFramePackage.TargetLoc = Character->GetActorLocation();
	for (const TPair<FName, UBoxComponent*>& Pair : Character->HitBoxMap)
	{
		FBoxInformation BoxInformation;
		BoxInformation.Location = Pair.Value->GetComponentLocation();
		BoxInformation.Rotation = Pair.Value->GetComponentRotation();
		BoxInformation.BoxExtent = Pair.Value->GetScaledBoxExtent();
		OutFramePackage.HitBoxInfo.Add(Pair.Key, BoxInformation);
	}
}

void ULagCompensationComponent::ShowFramePackage(const FFramePackage& InFramePackage, const FColor& Color) const
{
	for (const TPair<FName, FBoxInformation>& Pair : InFramePackage.HitBoxInfo)
	{
		DrawDebugBox(GetWorld(),
		             Pair.Value.Location,
		             Pair.Value.BoxExtent,
		             FQuat(Pair.Value.Rotation),
		             Color,
		             false, 4.f);
	}
}

FFramePackage ULagCompensationComponent::ServerSideRewind(const ABlasterCharacter* HitCharacter, float HitTime)
{
	if (!IsValid(HitCharacter)
		|| !IsValid(HitCharacter->GetLagCompensationComponent())
		|| HitCharacter->GetLagCompensationComponent()->FrameHistory.GetHead() == nullptr
		|| HitCharacter->GetLagCompensationComponent()->FrameHistory.GetTail() == nullptr)
		return FFramePackage();

	const TDoubleLinkedList<FFramePackage>& FrameHistoryList = HitCharacter->GetLagCompensationComponent()->
	                                                                         FrameHistory;
	const float OldestTime = FrameHistoryList.GetTail()->GetValue().Time;
	const float NewestTime = FrameHistoryList.GetHead()->GetValue().Time;
	FFramePackage CheckFrameHistory;
	if (OldestTime > HitTime)
	{
		return FFramePackage();
	}
	if (OldestTime == HitTime)
	{
		CheckFrameHistory = FrameHistoryList.GetTail()->GetValue();
	}
	else if (NewestTime <= HitTime)
	{
		CheckFrameHistory = FrameHistoryList.GetHead()->GetValue();
	}
	else
	{
		bool bShouldInterpolate = true;
		TDoubleLinkedList<FFramePackage>::TDoubleLinkedListNode* Younger = FrameHistoryList.GetHead();
		TDoubleLinkedList<FFramePackage>::TDoubleLinkedListNode* Older = Younger;
		while (Older->GetValue().Time > HitTime)
		{
			if (Older->GetNextNode() == nullptr) break;;
			Younger = Older;
			Older = Older->GetNextNode();
		}
		if (Older->GetValue().Time == HitTime)
		{
			CheckFrameHistory = Older->GetValue();
			bShouldInterpolate = false;
		}
		if (bShouldInterpolate)
		{
			CheckFrameHistory = LerpBetweenFrames(Older->GetValue(), Younger->GetValue(), HitTime);
		}
	}
	return CheckFrameHistory;
}

#if !UE_BUILD_SHIPPING
FFramePackage ULagCompensationComponent::CaptureFrameAtTime(float Time)
{
	return ServerSideRewind(Cast<ABlasterCharacter>(GetOwner()), Time);
}
#endif

FServerSideRewindResult ULagCompensationComponent::ServerFireSideCheck(const FVector_NetQuantize& TraceStartPoint,
                                                                       const FVector_NetQuantize& HitPoint,
                                                                       float HitTime)
{
	if (!IsHasAuthority()) return GetNotHitResult(HitPoint);
	if (!IsValid(GetWorld())) return GetNotHitResult(HitPoint);
#if !UE_BUILD_SHIPPING
	// A remote shooter's authoritative query is visible only on this world's host.
	FSRRewindDebug* Capture = nullptr;
	if (ABlasterCharacter* Host = FSRRewindDebug::LocalHost(GetWorld()))
	{
		if (ULagCompensationComponent* Viewer = Host->GetLagCompensationComponent(); IsValid(Viewer))
		{
			if (!Viewer->RewindDebug) Viewer->RewindDebug = FSRRewindDebug::Create(GetWorld());
			if (Viewer->RewindDebug->BeginShot(Character, TraceStartPoint, HitPoint, HitTime))
			{
				Capture = Viewer->RewindDebug.Get();
			}
		}
	}
#endif
	ABlasterGameState* GameState = Cast<ABlasterGameState>(GetWorld()->GetGameState());
	if (!IsValid(GameState)) return GetNotHitResult(HitPoint);
	TArray<ABlasterCharacter*> AllCheckedCharacters;
	GameState->GetAllBlasterCharacter(AllCheckedCharacters);
	if (AllCheckedCharacters.IsEmpty()) return GetNotHitResult(HitPoint);
	const FVector TraceDirection = (HitPoint - TraceStartPoint).GetSafeNormal();
	const FVector TraceEndPoint = TraceStartPoint + TRACE_LENGTH * TraceDirection;

	// TArray<FServerSideRewindResult> PassCheckedCharactersResult;
	FServerSideRewindResult NearlyPassChecked;
	for (ABlasterCharacter* HitTarget : AllCheckedCharacters)
	{
		if (!IsValid(HitTarget) || HitTarget == GetOwner()) continue;
		if (HitTarget->GetCurrentHealth() <= 0.f) continue;
		const FFramePackage HitFramePackage = ServerSideRewind(HitTarget, HitTime);
		if (!HitFramePackage.IsValid()) continue;
#if !UE_BUILD_SHIPPING
		if (Capture) Capture->Observe(HitFramePackage, HitTarget->GetLagCompensationComponent()->FrameHistory);
#endif
		FVector TargetLoc = HitFramePackage.TargetLoc;
		float MaxTraceLength = TRACE_LENGTH;
		MaxTraceLength += TargetRadius;
		//超出射程剔除
		if (FVector::DistSquared(TraceStartPoint, TargetLoc) > FMath::Square(MaxTraceLength))
		{
			continue;
		}
		//计算目标跟射线方向的投影
		FVector ToTarget = TargetLoc - TraceStartPoint;
		float ProjDist = FVector::DotProduct(ToTarget, TraceDirection);
		if (ProjDist < 0.0f)
		{
			//排除在背面的对象
			continue;
		}
		//找出在投影上最近的点
		const FVector ClosePoint = TraceStartPoint + TraceDirection * ProjDist;
		//判断是否与包围球相交
		// DrawDebugLine(GetWorld(),TargetLoc,ClosePoint,FColor::Red,true);
		const float DisSq = FVector::Dist(ClosePoint, TargetLoc);
		// DrawDebugSphere(GetWorld(),TargetLoc,TargetRadius,16,FColor::Green,true);
		if (DisSq < TargetRadius)
		{
			FServerSideRewindResult HitResult;
			ServerFireSideCheckHitActor(HitTarget, HitFramePackage, TraceStartPoint, TraceEndPoint, HitResult);
			if (HitResult.HitConfirm && IsValid(HitResult.HitActor))
			{
				if (!ServerSideCheckHitBarrier(TraceStartPoint, HitResult.HitPoint))
				{
					if (NearlyPassChecked.HitActor == nullptr)
					{
						NearlyPassChecked = HitResult;
					}
					else
					{
						if (NearlyPassChecked.HitDistance > HitResult.HitDistance)
						{
							NearlyPassChecked = HitResult;
						}
					}
#if !UE_BUILD_SHIPPING
					if (Capture && NearlyPassChecked.HitActor == HitTarget)
					{
						Capture->Observe(HitFramePackage, HitTarget->GetLagCompensationComponent()->FrameHistory,
						                 &NearlyPassChecked);
					}
#endif
				}
			}
		}
	}
	if (NearlyPassChecked.HitConfirm && IsValid(NearlyPassChecked.HitActor))
	{
		return NearlyPassChecked;
	}
	return GetNotHitResult(HitPoint);
}

TArray<FServerSideRewindResult> ULagCompensationComponent::ServerFireSideCheckPoints(
	const FVector_NetQuantize& TraceStartPoint,
	const TArray<FVector_NetQuantize>& HitPoints, float HitTime)
{
	if (!IsHasAuthority()) return GetNotHitResults(HitPoints);
	if (!IsValid(GetWorld())) return GetNotHitResults(HitPoints);
	ABlasterGameState* GameState = Cast<ABlasterGameState>(GetWorld()->GetGameState());
	if (!IsValid(GameState)) return GetNotHitResults(HitPoints);
	TArray<ABlasterCharacter*> AllCheckedCharacters;
	GameState->GetAllBlasterCharacter(AllCheckedCharacters);
	if (AllCheckedCharacters.IsEmpty()) return GetNotHitResults(HitPoints);

	TMap<const ABlasterCharacter*, FFramePackage> CachedCharacterFrameMap;
	TArray<FServerSideRewindResult> RewindResults;

	for (const FVector_NetQuantize& HitPoint : HitPoints)
	{
		const FVector TraceDirection = (HitPoint - TraceStartPoint).GetSafeNormal();
		const FVector TraceEndPoint = TraceStartPoint + TRACE_LENGTH * TraceDirection;
		const float MaxTraceLength = TRACE_LENGTH;
		FServerSideRewindResult NearlyPassChecked;

		for (ABlasterCharacter* HitTarget : AllCheckedCharacters)
		{
			if (!IsValid(HitTarget) || HitTarget == GetOwner()) continue;
			if (HitTarget->GetCurrentHealth() <= 0.f) continue;
			const FFramePackage* CachedFrame = CachedCharacterFrameMap.Find(HitTarget);
			if (CachedFrame == nullptr)
			{
				FFramePackage NewFrame = ServerSideRewind(HitTarget, HitTime);
				CachedFrame = &CachedCharacterFrameMap.Add(HitTarget, MoveTemp(NewFrame));
			}
			FVector TargetLoc = CachedFrame->TargetLoc;
			//超出射程剔除
			if (FVector::DistSquared(TraceStartPoint, TargetLoc) > FMath::Square(MaxTraceLength + TargetRadius))
			{
				continue;
			}
			//计算目标跟射线方向的投影
			FVector ToTarget = TargetLoc - TraceStartPoint;
			float ProjDist = FVector::DotProduct(ToTarget, TraceDirection);
			if (ProjDist < 0.0f)
			{
				//排除在背面的对象
				continue;
			}
			//找出在投影上最近的点
			const FVector ClosePoint = TraceStartPoint + TraceDirection * ProjDist;
			//判断是否与包围球相交
			const float DisSq = FVector::Dist(ClosePoint, TargetLoc);
			if (DisSq < TargetRadius)
			{
				FServerSideRewindResult HitResult;
				ServerFireSideCheckHitActor(HitTarget, *CachedFrame, TraceStartPoint, TraceEndPoint, HitResult);
				if (HitResult.HitConfirm && IsValid(HitResult.HitActor))
				{
					if (!ServerSideCheckHitBarrier(TraceStartPoint, HitResult.HitPoint))
					{
						if (NearlyPassChecked.HitActor == nullptr)
						{
							NearlyPassChecked = HitResult;
						}
						else
						{
							if (NearlyPassChecked.HitDistance > HitResult.HitDistance)
							{
								NearlyPassChecked = HitResult;
							}
						}
					}
				}
			}
		}
		if (NearlyPassChecked.HitConfirm && IsValid(NearlyPassChecked.HitActor))
		{
			RewindResults.Emplace(NearlyPassChecked);
		}
		else
		{
			RewindResults.Emplace(GetNotHitResult(HitPoint));
		}
	}
	return RewindResults;
}


//是否打到场景上的其他障碍物
bool ULagCompensationComponent::ServerSideCheckHitBarrier(const FVector& TraceStartPoint, const FVector& HitPoint) const
{
	if (GetWorld())
	{
		FHitResult HitResult;
		FCollisionObjectQueryParams ObjectQueryParams;
		ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldStatic);
		ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Params(FName("ServerSideCheckHitBarrier"), true);
		if (IsValid(GetOwner()))
		{
			Params.AddIgnoredActor(GetOwner());
		}
		if (GetWorld()->LineTraceSingleByObjectType(HitResult, TraceStartPoint, HitPoint, ObjectQueryParams,
		                                            Params))
		{
			if (HitResult.bBlockingHit)
			{
				return true;
			}
		}
		return false;
	}
	return true;
}

ABlasterPlayerController* ULagCompensationComponent::GetPlayerController()
{
	Character = Character == nullptr ? Cast<ABlasterCharacter>(GetOwner()) : Character;
	if (!IsValid(PlayerController))
	{
		PlayerController = Cast<ABlasterPlayerController>(Character->GetController());
	}
	return PlayerController;
}

ABlasterCharacter* ULagCompensationComponent::GetCharacter()
{
	Character = Character == nullptr ? Cast<ABlasterCharacter>(GetOwner()) : Character;
	return Character;
}

void ULagCompensationComponent::ServerFireSideCheckHitActor(ABlasterCharacter* HitActor,
                                                            const FFramePackage& HitFramePackage,
                                                            const FVector& TracePoint, const FVector& TraceEnd,
                                                            FServerSideRewindResult& OutResult)
{
	if (IsValid(HitActor) && IsValid(HitActor->GetLagCompensationComponent()))
	{
		if (HitFramePackage.IsValid())
		{
			FBoxHitResult BestResult;
			bool bAnyHit = false;
			for (const TPair<FName, FBoxInformation>& Pair : HitFramePackage.HitBoxInfo)
			{
				FBoxHitResult HitResult;
				ServerFireSideCheckHitActorBox(Pair.Value, TracePoint, TraceEnd, HitResult);
				if (!HitResult.HitConfirm) continue;
				HitResult.HitHead = (Pair.Key == FName("head"));
				if (!bAnyHit || HitResult.HitDistance < BestResult.HitDistance)
				{
					BestResult = HitResult;
					bAnyHit = true;
				}
			}
			if (bAnyHit)
			{
				OutResult.HitConfirm = true;
				OutResult.HitPoint = BestResult.HitPoint;
				OutResult.HitActor = HitActor;
				OutResult.HitHead = BestResult.HitHead;
				OutResult.HitDistance = BestResult.HitDistance;
			}
		}
	}
}

void ULagCompensationComponent::ServerFireSideCheckHitActorBox(const FBoxInformation& BoxInfo,
                                                               const FVector& TargetPoint,
                                                               const FVector& TraceEnd,
                                                               FBoxHitResult& OutResult)
{
	OutResult = FBoxHitResult();
	const FTransform BoxTransform(BoxInfo.Rotation, BoxInfo.Location);
	const FVector LocalStart = BoxTransform.InverseTransformPosition(TargetPoint);
	const FVector LocalEnd = BoxTransform.InverseTransformPosition(TraceEnd);

	const FVector LocalDelta = LocalEnd - LocalStart;

	float TEnter = -FLT_MAX;
	float TExit = FLT_MAX;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const float Min = -BoxInfo.BoxExtent[Axis];
		const float Max = BoxInfo.BoxExtent[Axis];

		const float Start = LocalStart[Axis];
		const float Delta = LocalDelta[Axis];

		if (FMath::IsNearlyZero(Delta))
		{
			if (Start < Min || Start > Max)
			{
				return;
			}
			continue;
		}

		float T1 = (Min - Start) / Delta;
		float T2 = (Max - Start) / Delta;
		if (T1 > T2)
		{
			Swap(T1, T2);
		}
		TEnter = FMath::Max(TEnter, T1);
		TExit = FMath::Min(TExit, T2);

		if (TEnter > TExit)
		{
			return;
		}
	}
	if (TExit < 0.f || TEnter > 1.f)
	{
		return;
	}
	const float HitT = FMath::Max(0.f, TEnter);
	const FVector LocalHitPoint = LocalStart + LocalDelta * HitT;
	OutResult.HitConfirm = true;
	OutResult.HitPoint = BoxTransform.TransformPosition(LocalHitPoint);
	OutResult.HitDistance = FVector::Dist(TargetPoint, OutResult.HitPoint);
}


FFramePackage ULagCompensationComponent::LerpBetweenFrames(const FFramePackage& InOlderFrame,
                                                           const FFramePackage& InYoungerFrame, float HitTime)
{
	const float Distance = InYoungerFrame.Time - InOlderFrame.Time;
	if (Distance <= SMALL_NUMBER) return InYoungerFrame;
	const float LerpFactory = FMath::Clamp((HitTime - InOlderFrame.Time) / Distance, 0.f, 1.f);
	FFramePackage LerpFrame;
	LerpFrame.Time = HitTime;
	LerpFrame.TargetLoc = FMath::Lerp(InOlderFrame.TargetLoc, InYoungerFrame.TargetLoc, LerpFactory);
	for (const TPair<FName, FBoxInformation>& Pair : InYoungerFrame.HitBoxInfo)
	{
		const FName BoxName = Pair.Key;
		const FBoxInformation* OlderBoxInfo = InOlderFrame.HitBoxInfo.Find(BoxName);
		if (OlderBoxInfo == nullptr) continue;
		const FBoxInformation* YoungerBoxInfo = InYoungerFrame.HitBoxInfo.Find(BoxName);
		if (YoungerBoxInfo == nullptr) continue;
		FBoxInformation LerpBoxInfo;
		LerpBoxInfo.Location = FMath::Lerp(OlderBoxInfo->Location, YoungerBoxInfo->Location, LerpFactory);
		LerpBoxInfo.Rotation = FQuat::Slerp(FQuat(OlderBoxInfo->Rotation), FQuat(YoungerBoxInfo->Rotation), LerpFactory)
			.Rotator();
		LerpBoxInfo.BoxExtent = YoungerBoxInfo->BoxExtent;
		LerpFrame.HitBoxInfo.Add(BoxName, LerpBoxInfo);
	}
	return LerpFrame;
}

void ULagCompensationComponent::ApplyHitActorDamageResult(const FServerSideRewindResult& ServerHitResult)
{
	if (ServerHitResult.HitConfirm && IsValid(ServerHitResult.HitActor))
	{
		if (IsHasAuthority())
		{
			float WeaponDamage = GetCurrentWeaponDamage(ServerHitResult.HitHead);
			if (WeaponDamage > 0.f)
			{
				AActor* HitActor = ServerHitResult.HitActor;
				if (HitActor != GetOwner() && HitActor->
					Implements<
						UInteractWithCrosshairsInterface>())
				{
					UGameplayStatics::ApplyDamage(HitActor, WeaponDamage, GetPlayerController(),
					                              GetCharacter(),
					                              UDamageType::StaticClass());
				}
			}
		}
	}
}

void ULagCompensationComponent::ApplyHitActorDamageResults(const TArray<FServerSideRewindResult>& ServerHitResults)
{
	if (ServerHitResults.IsEmpty()) return;
	TMap<AActor*, float> CharacterDamageMap;
	for (const FServerSideRewindResult& ServerHitResult : ServerHitResults)
	{
		if (ServerHitResult.HitConfirm && IsValid(ServerHitResult.HitActor))
		{
			if (IsHasAuthority())
			{
				float WeaponDamage = GetCurrentWeaponDamage(ServerHitResult.HitHead);
				if (WeaponDamage > 0.f)
				{
					AActor* HitActor = ServerHitResult.HitActor;
					if (HitActor != GetOwner() && HitActor->
						Implements<
							UInteractWithCrosshairsInterface>())
					{
						if (CharacterDamageMap.Contains(HitActor))
						{
							CharacterDamageMap[HitActor] += WeaponDamage;
						}
						else
						{
							CharacterDamageMap.Emplace(HitActor, WeaponDamage);
						}
					}
				}
			}
		}
	}
	if (CharacterDamageMap.IsEmpty()) return;
	for (const TPair<AActor*, float>& DamagePair : CharacterDamageMap)
	{
		UGameplayStatics::ApplyDamage(DamagePair.Key, DamagePair.Value, GetPlayerController(),
		                              GetCharacter(),
		                              UDamageType::StaticClass());
	}
}

float ULagCompensationComponent::GetCurrentWeaponDamage(bool bIsHead)
{
	Character = Character == nullptr ? Cast<ABlasterCharacter>(GetOwner()) : Character;
	if (IsValid(Character->GetCombatComponent()))
	{
		return Character->GetCombatComponent()->GetCurrentEquippedWeaponDamage(bIsHead);
	}
	return 0.f;
}

FServerSideRewindResult ULagCompensationComponent::GetNotHitResult(const FVector& HitPoint)
{
	FServerSideRewindResult OutResult;
	OutResult.HitPoint = HitPoint;
	return OutResult;
}

TArray<FServerSideRewindResult> ULagCompensationComponent::GetNotHitResults(
	const TArray<FVector_NetQuantize>& HitPoints)
{
	TArray<FServerSideRewindResult> Results;
	Results.Reserve(HitPoints.Num());
	for (const FVector_NetQuantize& HitPoint : HitPoints)
	{
		FServerSideRewindResult& Result = Results.AddDefaulted_GetRef();
		Result.HitPoint = HitPoint;
	}
	return Results;
}

bool ULagCompensationComponent::IsHasAuthority()
{
	Character = Character == nullptr ? Cast<ABlasterCharacter>(GetOwner()) : Character;
	return IsValid(Character) && Character->HasAuthority();
}
