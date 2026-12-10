// Copyright (c) 2026 Jin Park. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "AutoProfiler.h"
#include "HAL/IConsoleManager.h"
#include "BenchmarkController.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCurrentPIEEnded);

struct FCVarSnapshot
{
	FString Value;
	EConsoleVariableFlags Priority;
};


UCLASS()
class AUTOMATEDPROFILEREDITOR_API UBenchmarkController : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "Benchmark")
	void StartBenchmarkSession(AAutoProfiler* Profiler);
	void StartCameraTest(AAutoProfiler* Profiler);
	
	UFUNCTION(BlueprintCallable, Category = "Benchmark")
	void StartPIE();

	UFUNCTION(BlueprintCallable, Category = "Benchmark")
	void ScheduleNextPIE();

	UPROPERTY(BlueprintAssignable, Category = "Benchmark")
	FOnCurrentPIEEnded OnCurrentPIEEnded;

	int32 CurrentRunIndex = 0;
	int32 TotalRuns = 0;
	int32 NumScenarios = 0;
	int32 NumRepeat = 1;
	
	bool bIsBenchmarkSessionRunning = false;
	FString SessionOutputDirectory;
	
private:
	bool bIsCameraTest = false;
	FGuid SelectedProfilerGuid;
	TWeakObjectPtr<AAutoProfiler> ActiveRunProfiler;
	FString SessionBaselineName;
	bool bRunCompleted = false;
	TMap<FString, FCVarSnapshot> OriginalCVarStates;
	
	void OnPIEEnded(bool bIsSimulating);
	void OnProfilerReady(AAutoProfiler* Profiler);
	void OnProfilerRunCompleted(AAutoProfiler* Profiler);
	void EndBenchmarkSession(bool bCompleted);
	void SaveOriginalCVarStates(const AAutoProfiler& Profiler);
	void RestoreOriginalCVarStates();
	bool CreateSessionOutputDirectory();
	void UpdateSessionOutputDirectoryToReport();
};
