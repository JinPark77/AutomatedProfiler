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
	TMap<FString, FString> CVars;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UDataLayerAsset> DataLayer;
};


DECLARE_MULTICAST_DELEGATE_OneParam(FOnProfilerReady, AAutoProfiler*)
DECLARE_MULTICAST_DELEGATE_OneParam(FOnProfilerRunCompleted, AAutoProfiler*)


UCLASS()
class AUTOMATEDPROFILER_API AAutoProfiler : public AActor
{
	GENERATED_BODY()

public:	
	AAutoProfiler();
protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void StartScenario(int32 Index, int32 RepeatIndex, const FString& OutputDir, bool bInCaptureCSV = true);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MoveSpeed = 500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WarmUpDuration = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Benchmark", meta = (ClampMin = "1.0", Units = "s"))
	float StreamingTimeoutSeconds = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int NumFrames = -1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1"))
	int32 RepeatScenarios = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FProfilerScenario> Scenarios;

	static FOnProfilerReady OnProfilerReady;
	static FOnProfilerRunCompleted OnProfilerRunCompleted;
	
private:
	UCameraComponent* CameraComp = nullptr;
	USplineComponent* SplineComp = nullptr;
	bool bPendingPIEViewTarget = false;
	TSharedFuture<FString> CaptureResult;
	FString ExpectedCapturePath;
	float MovementElapsedTime = 0.f;
	float WarmUpElapsedTime = 0.f;
	double StreamingWaitStartTime = 0.0;
	EAutoProfilerState CurrentState = EAutoProfilerState::WaitingForStreaming;
	
	// The CSV profiler is process-wide. Only stop captures requested by this actor.
	bool bOwnCapture = false;
	bool bCaptureStartRequested = false;
	bool bCaptureCompleted = false;

	int CurrentScenarioIndex = INDEX_NONE;
	int CurrentRepeatIndex = INDEX_NONE;
	bool bScenarioStarted = false;
	bool bCaptureCSV = true;
	
	FString CaptureDestination =  FString("");
	FString Filename = FString("");
	


	void SwitchPIECamera(UCameraComponent* CameraComponent);
	float MakeCameraFollowSpline(UCameraComponent& CameraComponent, USplineComponent& SplineComponent, float Time);
	void CaptureCSVProfile();
	void EndCaptureCSVProfile();
	bool IsWarmUpComplete(float WarmUpElapsedTime);
	void ApplyCVarCommands(const TMap<FString, FString>& CVars);
	void SetDataLayerState(UDataLayerAsset* DataLayerAsset);
	bool IsDataLayerActivated(UDataLayerAsset* DataLayerAsset);
	bool IsStreamingReady();
	
};


