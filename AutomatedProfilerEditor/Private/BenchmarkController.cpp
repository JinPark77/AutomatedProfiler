// Fill out your copyright notice in the Description page of Project Settings.


#include "BenchmarkController.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"
#include "HAL/FileManager.h"
#include "Editor.h"
#include "ReportController.h"

void UBenchmarkController::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FEditorDelegates::EndPIE.AddUObject(this, &UBenchmarkController::OnPIEEnded);
	AAutoProfiler::OnProfilerReady.AddUObject(this, &UBenchmarkController::OnProfilerReady);
}

void UBenchmarkController::Deinitialize()
{
	Super::Deinitialize();
	FEditorDelegates::EndPIE.RemoveAll(this);
	AAutoProfiler::OnProfilerReady.RemoveAll(this);
}

void UBenchmarkController::StartBenchmarkSession(
	AAutoProfiler* Profiler)
{
	if (bIsBenchmarkSessionRunning || !IsValid(Profiler))
	{
		return;
	}

	if (!CreateSessionOutputDirectory())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Failed to create benchmark output directory")
		);

		return;
	}
	
	NumScenarios = Profiler->Scenarios.Num();
	NumRepeat = FMath::Max(1, Profiler->RepeatScenarios);
	TotalRuns = NumScenarios * NumRepeat;

	if (TotalRuns == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("Benchmark Scenarios is empty"));
		return;
	}

	CurrentRunIndex = 0;
	bIsBenchmarkSessionRunning = true;

	SaveOriginalCVarStates(*Profiler);

	StartPIE();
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

void UBenchmarkController::ScheduleNextPIE()
{
	FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateLambda([this](float DeltaTime)
		{
			if (!GEditor) return false;
			if (GEditor->PlayWorld)
			{
				return true;
			}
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

	if (!bIsBenchmarkSessionRunning)
	{
		return;
	}

	CurrentRunIndex++;

	if (CurrentRunIndex < TotalRuns)
	{
		ScheduleNextPIE();
	}
	else
	{
		EndBenchmarkSession();
	}
}

void UBenchmarkController::OnProfilerReady(
	AAutoProfiler* Profiler)
{
	if (!IsValid(Profiler)) return;
	if (!bIsBenchmarkSessionRunning) return;

	RestoreOriginalCVarStates();

	const int32 ScenarioIndex = CurrentRunIndex % NumScenarios;
	const int32 RepeatIndex = CurrentRunIndex / NumScenarios;

	UE_LOG(
		LogTemp,
		Display,
		TEXT("Scenario: %d | Repeat: %d | Run: %d/%d"),
		ScenarioIndex,
		RepeatIndex,
		CurrentRunIndex + 1,
		TotalRuns
	);

	Profiler->StartScenario(ScenarioIndex, RepeatIndex, SessionOutputDirectory);
}

void UBenchmarkController::EndBenchmarkSession()
{
	RestoreOriginalCVarStates();
	OriginalCVarStates.Empty();

	bIsBenchmarkSessionRunning = false;

	CurrentRunIndex = 0;
	TotalRuns = 0;
	NumScenarios = 0;
	NumRepeat = 1;

	UE_LOG(LogTemp, Display, TEXT("Completed Benchmark Session"));
}


void UBenchmarkController::SaveOriginalCVarStates(
	const AAutoProfiler& Profiler)
{
	OriginalCVarStates.Empty();

	for (const FProfilerScenario& Scenario : Profiler.Scenarios)
	{
		for (const auto& Pair : Scenario.CVars)
		{
			const FString& Name = Pair.Key;

			if (OriginalCVarStates.Contains(Name))
			{
				continue;
			}

			IConsoleVariable* CVar =
				IConsoleManager::Get().FindConsoleVariable(*Name);

			if (!CVar)
			{
				UE_LOG(LogTemp, Warning, TEXT("CVar not found: %s"), *Name);
				continue;
			}

			FCVarSnapshot Snapshot;
			Snapshot.Value = CVar->GetString();
			Snapshot.Priority = static_cast<EConsoleVariableFlags>(
				CVar->GetFlags() & ECVF_SetByMask
			);

			OriginalCVarStates.Add(Name, Snapshot);
		}
	}
}

void UBenchmarkController::RestoreOriginalCVarStates()
{
	for (const auto& Pair : OriginalCVarStates)
	{
		IConsoleVariable* CVar =
			IConsoleManager::Get().FindConsoleVariable(*Pair.Key);

		if (!CVar)
		{
			continue;
		}

		const FCVarSnapshot& Snapshot = Pair.Value;

		CVar->Set(*Snapshot.Value, ECVF_SetByConsole);
	}
}

bool UBenchmarkController::CreateSessionOutputDirectory()
{
	const FString Timestamp =
		FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S"));

	SessionOutputDirectory = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(
			FPaths::ProfilingDir(),
			TEXT("CSV"),
			Timestamp
		)
	);
	
	UpdateSessionOutputDirectoryToReport();
	
	return IFileManager::Get().MakeDirectory(
		*SessionOutputDirectory,
		true
	);
}

void UBenchmarkController::UpdateSessionOutputDirectoryToReport()
{
	if (UReportController* ReportController = GEditor ? GEditor->GetEditorSubsystem<UReportController>() : nullptr)
	{
		ReportController->SetSessionOutputDirectory(*SessionOutputDirectory);
	}
}
