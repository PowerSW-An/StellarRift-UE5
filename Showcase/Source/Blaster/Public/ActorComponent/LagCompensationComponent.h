// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LagCompensationComponent.generated.h"


class ABlasterCharacter;
class ABlasterPlayerController;

USTRUCT(BlueprintType)
struct FBoxInformation
{
	GENERATED_BODY()

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY()
	FVector BoxExtent = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FFramePackage
{
	GENERATED_BODY()

	UPROPERTY()
	float Time = 0.f;

	UPROPERTY()
	FVector TargetLoc = FVector::ZeroVector;

	UPROPERTY()
	TMap<FName, FBoxInformation> HitBoxInfo;

	bool IsValid() const
	{
		return !HitBoxInfo.IsEmpty();
	}
};

USTRUCT(Blueprintable)
struct FServerSideRewindResult
{
	GENERATED_BODY()

	UPROPERTY()
	bool HitConfirm = false;

	UPROPERTY()
	bool HitHead = false;

	UPROPERTY()
	float HitDistance = 0.f;

	UPROPERTY()
	ABlasterCharacter* HitActor = nullptr;

	UPROPERTY()
	FVector_NetQuantize HitPoint = FVector::ZeroVector;
};

USTRUCT(Blueprintable)
struct FBoxHitResult
{
	GENERATED_BODY()

	UPROPERTY()
	bool HitConfirm = false;

	UPROPERTY()
	float HitDistance = 0.f;

	UPROPERTY()
	bool HitHead = false;

	UPROPERTY()
	FVector HitPoint = FVector::ZeroVector;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class BLASTER_API ULagCompensationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	friend class ABlasterCharacter;
	friend class FStellarRewindGeometryTest;
	ULagCompensationComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	void ApplyHitActorDamageResult(const FServerSideRewindResult& ServerHitResult);
	void ApplyHitActorDamageResults(const TArray<FServerSideRewindResult>& ServerHitResults);
	FServerSideRewindResult ServerFireSideCheck(const FVector_NetQuantize& TraceStartPoint,
	                                            const FVector_NetQuantize& HitPoint, float HitTime);
	TArray<FServerSideRewindResult> ServerFireSideCheckPoints(const FVector_NetQuantize& TraceStartPoint,
	                                                          const TArray<FVector_NetQuantize>& HitPoints,
	                                                          float HitTime);

	/**Projectile ServerSideLag**/
	UPROPERTY(EditAnywhere, Category="ProjectileLag")
	float InterpolationBackTime = 0.033f;

	UPROPERTY(EditAnywhere, Category="ProjectileLag")
	float MaxRewindBackTime = 0.2f;
	

	/**
	 * 轨迹批量判定（终局重放用）
	 * 外层角色、内层段、每角色维护一个历史链表游标 —— O(帧数) 而不是 O(段数 × 帧数)
	 *
	 * @param TrailLocations  服务器记录的弹体轨迹（等长、时间递增）
	 *  @param TrailTimes  服务器记录的弹体轨迹（等长、时间递增）
	 * @param BackTime                     OWTT + InterpolationBackTime
	 * @param Radius                       弹体半径 + 宽容
	 * @param IgnoreActor                  射手
	 * @param Out                          最早命中结果
	 */
	bool ServerBallisticTrailCheck(const TArray<FVector>& TrailLocations,
								   const TArray<float>& TrailTimes,
								   float BackTime, float Radius,
								   const AActor* IgnoreActor,
								   FServerSideRewindResult& Out);

#if !UE_BUILD_SHIPPING
	/** Capture-only: sample this character's recorded pose at a historical time. */
	FFramePackage CaptureFrameAtTime(float Time);
#endif


	/*******************************/

protected:
	void SaveTickFramePackage();
	void SaveFramePackage(FFramePackage& OutFramePackage);
	void ShowFramePackage(const FFramePackage& InFramePackage, const FColor& Color) const;
	FFramePackage ServerSideRewind(const ABlasterCharacter* HitCharacter, float HitTime);

	void ServerFireSideCheckHitActor(ABlasterCharacter* HitActor, const FFramePackage& HitFramePackage,
	                                 const FVector& TracePoint,
	                                 const FVector& TraceEnd, FServerSideRewindResult& OutResult);
	void ServerFireSideCheckHitActorBox(const FBoxInformation& BoxInfo, const FVector& TargetPoint,
	                                    const FVector& TraceEnd, FBoxHitResult& OutResult);
	TDoubleLinkedList<FFramePackage> FrameHistory;
	FFramePackage LerpBetweenFrames(const FFramePackage& InOlderFrame, const FFramePackage& InYoungerFrame,
	                                float HitTime);

	float GetCurrentWeaponDamage(bool bIsHead);

	FServerSideRewindResult GetNotHitResult(const FVector& HitPoint);
	TArray<FServerSideRewindResult> GetNotHitResults(const TArray<FVector_NetQuantize>& HitPoints);

private:
#if !UE_BUILD_SHIPPING
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	TSharedPtr<class FSRRewindDebug> RewindDebug;
#endif

	UPROPERTY()
	ABlasterCharacter* Character;

	UPROPERTY()
	ABlasterPlayerController* PlayerController;

	UPROPERTY(EditAnywhere)
	float MaxRecordTime = 1.f;

	UPROPERTY(EditAnywhere)
	bool bIsRecording = true;
	
	UPROPERTY(EditAnywhere)
	float TargetRadius = 300.f;

	bool IsHasAuthority();
	bool ServerSideCheckHitBarrier(const FVector& TraceStartPoint, const FVector& HitPoint) const;
	ABlasterPlayerController* GetPlayerController();
	ABlasterCharacter* GetCharacter();
};
