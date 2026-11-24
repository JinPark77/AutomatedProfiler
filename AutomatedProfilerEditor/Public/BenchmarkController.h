// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "AutoProfiler.h"
#include "BenchmarkController.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCurrentPIEEnded);

UCLASS()
class AUTOMATEDPROFILEREDITOR_API UBenchmarkController : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "Benchmark")
	void StartPIE();

	UFUNCTION(BlueprintCallable, Category = "Benchmark")
	void ScheduleNextPIE(AAutoProfiler* Profiler, int32 NextScenarioIndex);

	UPROPERTY(BlueprintAssignable, Category = "Benchmark")
	FOnCurrentPIEEnded OnCurrentPIEEnded;

	
	
private:
	void OnPIEEnded(bool bIsSimulating);
};
