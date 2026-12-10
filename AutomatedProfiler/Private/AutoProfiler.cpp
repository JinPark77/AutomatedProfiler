// Copyright (c) 2026 Jin Park. All rights reserved.


#include "AutoProfiler.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "WorldPartition/DataLayer/DataLayerManager.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

CSV_DEFINE_CATEGORY(AutoProfiler, true);

FOnProfilerReady AAutoProfiler::OnProfilerReady;
FOnProfilerRunCompleted AAutoProfiler::OnProfilerRunCompleted;

// Sets default values
AAutoProfiler::AAutoProfiler()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

}

// Called when the game starts or when spawned
void AAutoProfiler::BeginPlay()
{
	Super::BeginPlay();

	// Init camera and spline components
	CameraComp = FindComponentByClass<UCameraComponent>();
	SplineComp = FindComponentByClass<USplineComponent>();
	
	OnProfilerReady.Broadcast(this);
}

void AAutoProfiler::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if CSV_PROFILER
	if (bOwnCapture)
	{
		EndCaptureCSVProfile();
	}
#endif
	Super::EndPlay(EndPlayReason);
}

void AAutoProfiler::StartScenario(int32 Index, int32 RepeatIndex, const FString& OutputDir, bool bInCaptureCSV)
{
	if (bScenarioStarted)
	{
		return;
	}

	if (!Scenarios.IsValidIndex(Index))
	{
		return;
	}

	CurrentScenarioIndex = Index;
	CurrentRepeatIndex = RepeatIndex;
	CaptureDestination = OutputDir;
	bCaptureCSV = bInCaptureCSV;
	bPendingPIEViewTarget = GetWorld()->WorldType == EWorldType::PIE && IsValid(CameraComp);
	if (IsValid(CameraComp) && IsValid(SplineComp))
	{
		MakeCameraFollowSpline(*CameraComp, *SplineComp, 0);
	}

	const FProfilerScenario& Scenario = Scenarios[CurrentScenarioIndex];

	ApplyCVarCommands(Scenario.CVars);
	SetDataLayerState(Scenario.DataLayer);

	StreamingWaitStartTime = FPlatformTime::Seconds();
	bScenarioStarted = true;
}

// Called every frame
void AAutoProfiler::Tick(float DeltaTime)
{

	Super::Tick(DeltaTime);

	if (!bScenarioStarted) return;
	if (!IsValid(CameraComp) || !IsValid(SplineComp)) return;
	SwitchPIECamera(CameraComp);

	switch (CurrentState)
	{
	case EAutoProfilerState::WaitingForStreaming:
		{
			const bool bIsDataLayerReady = Scenarios.IsEmpty() || IsDataLayerActivated(Scenarios[CurrentScenarioIndex].DataLayer);
			const bool bIsStreamingReady = IsStreamingReady();

			if (bIsDataLayerReady && bIsStreamingReady)
			{
				UE_LOG(LogTemp, Display, TEXT("Streaming data layer ready"));
				CurrentState = EAutoProfilerState::WarmUp;
			}
			else if (const double WaitSeconds = FPlatformTime::Seconds() - StreamingWaitStartTime;
				WaitSeconds >= FMath::Max(1.f, StreamingTimeoutSeconds))
			{
				const FProfilerScenario& Scenario = Scenarios[CurrentScenarioIndex];
				UE_LOG(LogTemp, Error,
					TEXT("Scenario '%s' timed out waiting for streaming after %.1f s. Data Layer (%s): %s. World streaming: %s."),
					*Scenario.ScenarioName, WaitSeconds, *GetNameSafe(Scenario.DataLayer.Get()),
					bIsDataLayerReady ? TEXT("ready") : TEXT("not activated"),
					bIsStreamingReady ? TEXT("ready") : TEXT("not completed"));

				bScenarioStarted = false;
#if WITH_EDITOR
				// EndPIE cancels the session when no run-completed signal was sent.
				if (GEditor && GetWorld()->WorldType == EWorldType::PIE)
				{
					GEditor->RequestEndPlayMap();
				}
#endif
			}
			break;
		}
	case EAutoProfilerState::WarmUp:
		{
			WarmUpElapsedTime += DeltaTime;
			if (IsWarmUpComplete(WarmUpElapsedTime))
			{
				CurrentState = EAutoProfilerState::Capturing;
			}

			break;
		}

	case EAutoProfilerState::Capturing:
		{
#if CSV_PROFILER
			if (bCaptureCSV && !bCaptureStartRequested)
			{
				CaptureCSVProfile();

				if (bOwnCapture)
				{
					bCaptureStartRequested = true;
				}

				// The profiler processes the start request at the next frame boundary.
				break;
			}
#endif

			const float SplineDistance = MakeCameraFollowSpline(*CameraComp, *SplineComp, MovementElapsedTime);
			MovementElapsedTime += DeltaTime;
#if CSV_PROFILER
			if (bOwnCapture && FCsvProfiler::Get()->IsCapturing())
			{
				CSV_CUSTOM_STAT(AutoProfiler, SplineDist, SplineDistance, ECsvCustomStatOp::Set);
			}
			else
			{
				bOwnCapture = false;
			}
#endif
			if (SplineDistance >= SplineComp->GetSplineLength())
			{
				if (bCaptureCSV)
				{
					EndCaptureCSVProfile();
					CurrentState = EAutoProfilerState::Saving;
				}
				else
				{
					CurrentState = EAutoProfilerState::Completed;
				}
			}
	
			break;
		}

	case EAutoProfilerState::Saving:
		{
#if CSV_PROFILER
			// The CSV profiler can still collect the frame after the stop request.
			if (bCaptureCompleted && CaptureResult.IsValid() && !CaptureResult.IsReady()
				&& FCsvProfiler::Get()->IsCapturing())
			{
				CSV_CUSTOM_STAT(AutoProfiler, SplineDist, SplineComp->GetSplineLength(), ECsvCustomStatOp::Set);
			}
			if (!bCaptureCompleted)
			{
				EndCaptureCSVProfile();
			}
			
			// A frame-limited capture can finish without a future owned by this actor.
			FCsvProfiler* Profiler = FCsvProfiler::Get();
			if (Profiler->IsCapturing() || Profiler->IsWritingFile()
				|| (CaptureResult.IsValid() && !CaptureResult.IsReady()))
			{
				break;
			}
#endif
			CurrentState = EAutoProfilerState::Completed;
			
			break;
		}
	case EAutoProfilerState::Completed:
		{
#if WITH_EDITOR
			if (GetWorld()->WorldType == EWorldType::PIE && GEditor)
			{
				bScenarioStarted = false;
				if (!bCaptureCSV || (!ExpectedCapturePath.IsEmpty() && IFileManager::Get().FileSize(*ExpectedCapturePath) > 0))
				{
					OnProfilerRunCompleted.Broadcast(this);
				}
				else
				{
					UE_LOG(LogTemp, Error, TEXT("Benchmark CSV was not saved: %s"), *ExpectedCapturePath);
				}
				GEditor->RequestEndPlayMap();
			}

			
#endif
			break;
		}
	}
	
}

void AAutoProfiler::SwitchPIECamera(UCameraComponent* CameraComponent)
{
	if (bPendingPIEViewTarget && IsValid(CameraComp))
	{
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		if (PlayerController && PlayerController->IsLocalController())
		{
			CameraComp->Activate();
			PlayerController->SetViewTarget(this);
			bPendingPIEViewTarget = false;
		}
	}
}

float AAutoProfiler::MakeCameraFollowSpline(UCameraComponent& CameraComponent, USplineComponent& SplineComponent, float Time)
{
	const float SplineLen = SplineComponent.GetSplineLength();
	float Distance = Time * MoveSpeed;
	Distance = FMath::Clamp(Distance, 0.f, SplineLen);
	// Eye level offset
	const FVector CamZOffset = FVector(0,0,160.f);
	
	const FVector CurrentLoc = SplineComponent.GetWorldLocationAtDistanceAlongSpline(Distance);
	const FRotator CurrentRot = SplineComponent.GetWorldRotationAtDistanceAlongSpline(Distance);
	CameraComponent.SetWorldLocation(CurrentLoc + CamZOffset);
	CameraComponent.SetWorldRotation(CurrentRot);
	
	return Distance;
}

void AAutoProfiler::CaptureCSVProfile()
{
#if CSV_PROFILER
	if (FCsvProfiler* Profiler = FCsvProfiler::Get())
	{
		if (!Profiler->IsCapturing() && !Profiler->IsWritingFile())
		{
			FString CurrentName = Scenarios[CurrentScenarioIndex].ScenarioName;
			FDateTime Now = FDateTime::Now();

			FString DateStr = Now.ToString(TEXT("%Y-%m-%d"));
			FString TimeStr = Now.ToString(TEXT("%H-%M-%S"));

			FString FinalFileName = FString::Printf(
				TEXT("%s_R%d_%s_%s.csv"),
				*CurrentName,
				CurrentRepeatIndex + 1,
				*DateStr,
				*TimeStr
			);
			
			ExpectedCapturePath = FPaths::Combine(CaptureDestination, FinalFileName);
			Profiler->BeginCapture(NumFrames, CaptureDestination, FinalFileName);
			bOwnCapture = true;
		}
	}
	
#endif
	
}

void AAutoProfiler::EndCaptureCSVProfile()
{
#if CSV_PROFILER
	if (FCsvProfiler* Profiler = FCsvProfiler::Get())
	{
		if (bOwnCapture && Profiler->IsCapturing())
		{
			CaptureResult = Profiler->EndCapture();
			bCaptureCompleted = true;
			bOwnCapture = false;
		}
	}
#endif
}

bool AAutoProfiler::IsWarmUpComplete(float WarmUpElapsed)
{
	return WarmUpElapsed >= WarmUpDuration;
}

void AAutoProfiler::ApplyCVarCommands(const TMap<FString, FString>& CVars)
{
	for (const auto& Pair : CVars)
	{
		IConsoleVariable* CVar =
			IConsoleManager::Get().FindConsoleVariable(*Pair.Key);

		if (!CVar)
		{
			UE_LOG(LogTemp, Warning, TEXT("CVar not found: %s"), *Pair.Key);
			continue;
		}

		CVar->Set(*Pair.Value, ECVF_SetByConsole);
	}
}

void AAutoProfiler::SetDataLayerState(UDataLayerAsset* DataLayerAsset)
{
	UDataLayerManager* DLManager = UDataLayerManager::GetDataLayerManager(GetWorld());
	if (IsValid(DLManager) && IsValid(DataLayerAsset))
	{
		DLManager->SetDataLayerRuntimeState(DataLayerAsset,EDataLayerRuntimeState::Activated);
	}
	
}

bool AAutoProfiler::IsDataLayerActivated(UDataLayerAsset* DataLayerAsset)
{
	// Still runs the test even though the data layer entry is empty
	if (DataLayerAsset == nullptr) return true;
	
	UDataLayerManager* DLManager = UDataLayerManager::GetDataLayerManager(GetWorld());
	if (!IsValid(DLManager)) return false;
	
	const UDataLayerInstance* Instance =
		DLManager->GetDataLayerInstanceFromAsset(DataLayerAsset);

	if (!IsValid(Instance)) return false;

	return DLManager->GetDataLayerInstanceEffectiveRuntimeState(Instance)
		== EDataLayerRuntimeState::Activated;
	
}

bool AAutoProfiler::IsStreamingReady()
{
	UWorldPartitionSubsystem* WPSystem = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
	if (!IsValid(WPSystem)) return false;
	
	return WPSystem->IsStreamingCompleted();
	
}

