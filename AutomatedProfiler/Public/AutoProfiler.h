// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraComponent.h"
#include "Components/SplineComponent.h"
#include "WorldPartition/DataLayer/DataLayerAsset.h"
#include "AutoProfiler.generated.h"

enum class EAutoProfilerState
{
	WaitingForStreaming,
	WarmUp,
	Capturing,
	Saving,
	Completed
};

USTRUCT(BlueprintType)
struct FProfilerScenario
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ScenarioName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> CVarCommands;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UDataLayerAsset> DataLayer;
};



UCLASS()
class AUTOMATEDPROFILER_API AAutoProfiler : public AActor
{
	GENERATED_BODY()

public:	
	// Sets default values for this actor's properties
	AAutoProfiler();
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void SetNextScenarioIndex(int32 Index);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MoveSpeed = 500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WarmUpDuration = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString CaptureDestination =  FString("");
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Filename = FString("");
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int NumFrames = -1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FProfilerScenario> Scenarios;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int CurrentScenarioIndex = 0;
	
private:
	UCameraComponent* CameraComp = nullptr;
	USplineComponent* SplineComp = nullptr;
	bool bPendingPIEViewTarget = false;
	TSharedFuture<FString> CaptureResult;
	float MovementElapsedTime = 0.f;
	float WarmUpElapsedTime = 0.f;
	EAutoProfilerState CurrentState = EAutoProfilerState::WaitingForStreaming;
	
	bool bOwnCapture = false;
	bool bCaptureStartRequested = false;
	bool bCaptureCompleted = false;



	
	void SwitchPIECamera(UCameraComponent* CameraComponent);
	bool MakeCameraFollowSpline(UCameraComponent& CameraComponent, USplineComponent& SplineComponent, float Time);
	void CaptureCSVProfile();
	void EndCaptureCSVProfile();
	bool IsWarmUpComplete(float WarmUpElapsedTime);
	void ApplyCVarCommands(const TArray<FString>& CVars);
	void SetDataLayerState(UDataLayerAsset* DataLayerAsset);
	bool IsDataLayerActivated(UDataLayerAsset* DataLayerAsset);
	bool IsStreamingReady();
};


