// Fill out your copyright notice in the Description page of Project Settings.


#include "AutoProfiler.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "WorldPartition/DataLayer/DataLayerManager.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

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

	CameraComp = FindComponentByClass<UCameraComponent>();
	SplineComp = FindComponentByClass<USplineComponent>();
	bPendingPIEViewTarget = GetWorld()->WorldType == EWorldType::PIE && IsValid(CameraComp);

	// Running the first scenario for now
	if (!Scenarios.IsEmpty())
	{
		ApplyCVarCommands(Scenarios[CurrentScenarioIndex].CVarCommands);
		SetDataLayerState(Scenarios[CurrentScenarioIndex].DataLayer);
	}
	

	if (IsValid(CameraComp) && IsValid(SplineComp))
	{
		SwitchPIECamera(CameraComp);
		MakeCameraFollowSpline(*CameraComp, *SplineComp, 0);
	}
	
	UE_LOG(LogTemp, Display, TEXT("Current Index: %d"), CurrentScenarioIndex);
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


// Called every frame
void AAutoProfiler::Tick(float DeltaTime)
{

	Super::Tick(DeltaTime);

	if (!IsValid(CameraComp) || !IsValid(SplineComp)) return;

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
			else
			{
				UE_LOG(LogTemp, Display, TEXT("Waiting : DataLayer = %d, Streaming= %d"),bIsDataLayerReady, bIsStreamingReady);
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
			if (!bCaptureStartRequested)
			{
				CaptureCSVProfile();

				if (bOwnCapture)
				{
					bCaptureStartRequested = true;
				}
			}

			MovementElapsedTime += DeltaTime;
			bool bReachedEnd = MakeCameraFollowSpline(*CameraComp, *SplineComp, MovementElapsedTime);
			if (bReachedEnd)
			{
				CurrentState = EAutoProfilerState::Saving;
			}
	
			break;
		}

	case EAutoProfilerState::Saving:
		{
			if (!bCaptureCompleted)
			{
				EndCaptureCSVProfile();
			}
			
			if (CaptureResult.IsValid() && CaptureResult.IsReady())
			{
				CurrentState = EAutoProfilerState::Completed;
			}
			
			break;
		}
	case EAutoProfilerState::Completed:
		{
#if WITH_EDITOR
			if (GetWorld()->WorldType == EWorldType::PIE && CaptureResult.IsValid())
			{
				if (GEditor)
				{
					GEditor->RequestEndPlayMap();
				}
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

bool AAutoProfiler::MakeCameraFollowSpline(UCameraComponent& CameraComponent, USplineComponent& SplineComponent ,float Time)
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
	
	return Distance >= SplineLen;
}

void AAutoProfiler::CaptureCSVProfile()
{
#if CSV_PROFILER
	if (FCsvProfiler* Profiler = FCsvProfiler::Get())
	{
		if (!Profiler->IsCapturing())
		{
			Profiler->BeginCapture(NumFrames, CaptureDestination, Filename);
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

void AAutoProfiler::ApplyCVarCommands(const TArray<FString>& CVars)
{
	if (!GEngine) return;
	
	for (const FString& Cvar : CVars)
	{

		GEngine->Exec(GetWorld(), *Cvar);
	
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

void AAutoProfiler::SetNextScenarioIndex(int32 Index)
{
	CurrentScenarioIndex = Index;
}
