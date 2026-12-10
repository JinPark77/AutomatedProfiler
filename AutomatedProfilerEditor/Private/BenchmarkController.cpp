// Copyright (c) 2026 Jin Park. All rights reserved.


#include "BenchmarkController.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"
#include "HAL/FileManager.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "ReportController.h"

void UBenchmarkController::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FEditorDelegates::EndPIE.AddUObject(this, &UBenchmarkController::OnPIEEnded);
	AAutoProfiler::OnProfilerReady.AddUObject(this, &UBenchmarkController::OnProfilerReady);
	AAutoProfiler::OnProfilerRunCompleted.AddUObject(this, &UBenchmarkController::OnProfilerRunCompleted);
}

void UBenchmarkController::Deinitialize()
{
	Super::Deinitialize();
	FEditorDelegates::EndPIE.RemoveAll(this);
	AAutoProfiler::OnProfilerReady.RemoveAll(this);
	AAutoProfiler::OnProfilerRunCompleted.RemoveAll(this);
}

void UBenchmarkController::StartBenchmarkSession(
	AAutoProfiler* Profiler)
{
	if (!GEditor || GEditor->IsPlaySessionInProgress() || bIsBenchmarkSessionRunning
		|| !IsValid(Profiler) || Profiler->GetWorld() != GEditor->GetEditorWorldContext().World()
		|| !Profiler->GetActorInstanceGuid().IsValid() || Profiler->Scenarios.IsEmpty()
		|| !Profiler->FindComponentByClass<UCameraComponent>() || !Profiler->FindComponentByClass<USplineComponent>())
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

	SelectedProfilerGuid = Profiler->GetActorInstanceGuid();
	SessionBaselineName = Profiler->Scenarios[0].ScenarioName;
	CurrentRunIndex = 0;
	bIsBenchmarkSessionRunning = true;

	SaveOriginalCVarStates(*Profiler);

	StartPIE();
}

void UBenchmarkController::StartCameraTest(AAutoProfiler* Profiler)
{
	if (!GEditor || GEditor->IsPlaySessionInProgress() || bIsBenchmarkSessionRunning
		|| !IsValid(Profiler) || Profiler->GetWorld() != GEditor->GetEditorWorldContext().World()
		|| !Profiler->GetActorInstanceGuid().IsValid() || Profiler->Scenarios.IsEmpty())
	{
		return;
	}

	if (!Profiler->FindComponentByClass<UCameraComponent>() || !Profiler->FindComponentByClass<USplineComponent>())
	{
		UE_LOG(LogTemp, Warning, TEXT("Test Camera requires camera and spline components on the selected profiler"));
		return;
	}

	SelectedProfilerGuid = Profiler->GetActorInstanceGuid();
	bIsCameraTest = true;
	bIsBenchmarkSessionRunning = true;
	CurrentRunIndex = 0;
	NumScenarios = 1;
	NumRepeat = 1;
	TotalRuns = 1;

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
		FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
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

	// EndPIE also fires when the user stops a run before it completes.
	const bool bCompletedRun = bRunCompleted;
	bRunCompleted = false;
	ActiveRunProfiler.Reset();
	if (!bCompletedRun)
	{
		EndBenchmarkSession(false);
		return;
	}

	CurrentRunIndex++;

	if (CurrentRunIndex < TotalRuns)
	{
		ScheduleNextPIE();
	}
	else
	{
		EndBenchmarkSession(true);
	}
}

void UBenchmarkController::OnProfilerReady(
	AAutoProfiler* Profiler)
{
	if (!IsValid(Profiler)) return;
	if (!bIsBenchmarkSessionRunning) return;
	// Each PIE instance can broadcast readiness. Only start the selected profiler once per run.
	if (Profiler->GetWorld()->WorldType != EWorldType::PIE
		|| Profiler->GetActorInstanceGuid() != SelectedProfilerGuid || ActiveRunProfiler.IsValid())
	{
		return;
	}

	ActiveRunProfiler = Profiler;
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

	Profiler->StartScenario(ScenarioIndex, RepeatIndex, bIsCameraTest ? FString() : SessionOutputDirectory, !bIsCameraTest);
}

void UBenchmarkController::OnProfilerRunCompleted(AAutoProfiler* Profiler)
{
	if (bIsBenchmarkSessionRunning && ActiveRunProfiler.Get() == Profiler)
	{
		bRunCompleted = true;
	}
}

void UBenchmarkController::EndBenchmarkSession(bool bCompleted)
{
	RestoreOriginalCVarStates();
	OriginalCVarStates.Empty();

	bIsBenchmarkSessionRunning = false;

	CurrentRunIndex = 0;
	TotalRuns = 0;
	NumScenarios = 0;
	NumRepeat = 1;

	// Publish report inputs only after every planned run has completed.
	if (bCompleted && !bIsCameraTest)
	{
		UpdateSessionOutputDirectoryToReport();
	}
	bIsCameraTest = false;
	SelectedProfilerGuid.Invalidate();
	SessionBaselineName.Reset();

	UE_LOG(LogTemp, Display, TEXT("%s Benchmark Session"), bCompleted ? TEXT("Completed") : TEXT("Cancelled"));
}


void UBenchmarkController::SaveOriginalCVarStates(
	const AAutoProfiler& Profiler)
{
	OriginalCVarStates.Empty();

	for (const FProfilerScenario& Scenario : MakeArrayView(Profiler.Scenarios).Left(NumScenarios))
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
	
	return IFileManager::Get().MakeDirectory(
		*SessionOutputDirectory,
		true
	);
}

void UBenchmarkController::UpdateSessionOutputDirectoryToReport()
{
	if (UReportController* ReportController = GEditor ? GEditor->GetEditorSubsystem<UReportController>() : nullptr)
	{
		FBenchmarkReportConfig Config = ReportController->GetConfig();
		Config.ExportConfig.BaselineName = SessionBaselineName;
		ReportController->SetConfig(MoveTemp(Config));
		ReportController->SetSessionOutputDirectory(SessionOutputDirectory);
	}
}
