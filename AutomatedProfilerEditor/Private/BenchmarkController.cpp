// Fill out your copyright notice in the Description page of Project Settings.


#include "BenchmarkController.h"
#include "Editor.h"

void UBenchmarkController::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FEditorDelegates::EndPIE.AddUObject(this, &UBenchmarkController::OnPIEEnded);
}

void UBenchmarkController::Deinitialize()
{
	Super::Deinitialize();
	FEditorDelegates::EndPIE.RemoveAll(this);
}

void UBenchmarkController::StartPIE()
{
	if (!GEditor) return;
	if (GEditor->PlayWorld)
	{
		UE_LOG(LogTemp, Display, TEXT("PIE world still exists"));
		return;
	
	}
	FRequestPlaySessionParams Params;
	Params.WorldType = EPlaySessionWorldType::PlayInEditor;
	Params.SessionDestination = EPlaySessionDestinationType::InProcess;
		
	GEditor->RequestPlaySession(Params);
	UE_LOG(LogTemp, Display, TEXT("PIE start requested"));
}

void UBenchmarkController::ScheduleNextPIE(AAutoProfiler* Profiler, int32 NextScenarioIndex)
{
	FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateLambda([this, Profiler, NextScenarioIndex](float DeltaTime)
		{
			if (!GEditor) return false;
			if (GEditor->PlayWorld)
			{
				return true;
			}
			Profiler->SetNextScenarioIndex(NextScenarioIndex);
			StartPIE();
			return false; }),0.f);
}

void UBenchmarkController::OnPIEEnded(bool bIsSimulating)
{
	UE_LOG(LogTemp, Display, TEXT("OnPIEEnded"));
	if (OnCurrentPIEEnded.IsBound())
	{
		OnCurrentPIEEnded.Broadcast();
	}
}
