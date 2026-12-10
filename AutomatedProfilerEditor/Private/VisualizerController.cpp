// Copyright (c) 2026 Jin Park. All rights reserved.

#include "VisualizerController.h"
#include "BenchmarkVisualizer.h"
#include "Misc/FileHelper.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool UVisualizerController::LoadAnalysisData(const FString& FilePath)
{
	FString JsonString;

	if(!FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load analysis file : %s"), *FilePath);
		return false;
	}
	
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);

	bool bDeserialized = FJsonSerializer::Deserialize(Reader, Root);
	if (!bDeserialized || !Root.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load analysis json object"));
		return false;
	}
	FVisualizationData ParsedData;
	if (!ParseConfig(*Root, ParsedData) ||
		!ParseAbsoluteData(*Root, ParsedData) ||
		!ParseComparisonData(*Root, ParsedData) ||
		!ValidateVisualizationData(ParsedData))
	{
	UE_LOG(LogTemp, Error, TEXT("Could not parse or validate visualization data: %s"), *FilePath);
		return false;
	}	

	VisualizationData = MoveTemp(ParsedData);
	
	return true;
	
}

TArray<FString> UVisualizerController::GetScenarioNames(EVisualizationType Mode) const
{
	const TArray<FScenarioVisualizationData>& Scenarios = Mode == EVisualizationType::Comparison
		? VisualizationData.ComparisonData
		: VisualizationData.AbsoluteData;

	TArray<FString> Names;
	Names.Reserve(Scenarios.Num());
	for (const FScenarioVisualizationData& Scenario : Scenarios)
	{
		if (Mode == EVisualizationType::Comparison ? !Scenario.MetricValues.IsEmpty() : !Scenario.SegmentValues.IsEmpty())
		{
			Names.Add(Scenario.ScenarioName);
		}
	}
	return Names;
}

bool UVisualizerController::ParseConfig(const FJsonObject& Root, FVisualizationData& OutData)
{
	const TSharedPtr<FJsonObject>* Config = nullptr;
	if(!Root.TryGetObjectField(TEXT("config"), Config))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load config"));
		return false;
	}
	
	const FJsonObject& ConfigObject = **Config;

	const bool bGetBaselineName = ConfigObject.TryGetStringField(TEXT("baseline_name"), OutData.BaselineName);
	const bool bGetSegmentSize = ConfigObject.TryGetNumberField(TEXT("segment_size"), OutData.SegmentSize);
	const bool bGetFramebudgetMs = ConfigObject.TryGetNumberField(TEXT("frame_budget_ms"), OutData.FrameBudgetMs);
	const bool bGetThresholdPct = ConfigObject.TryGetNumberField(TEXT("threshold_pct"), OutData.ThresholdPct);

	if (!bGetBaselineName || !bGetSegmentSize || !bGetThresholdPct || !bGetFramebudgetMs)
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to parse config fields"));
		return false;
	}

	if (OutData.BaselineName.IsEmpty() ||
		OutData.SegmentSize <= 0.0 ||
		OutData.FrameBudgetMs <= 0.0 ||
		OutData.ThresholdPct < 0.0)
	{
		UE_LOG(LogTemp, Error, TEXT("Invalid config values"));
		return false;
	}
	return true;

}

bool UVisualizerController::ParseAbsoluteData(const FJsonObject& Root, FVisualizationData& OutData)
{
	const TArray<TSharedPtr<FJsonValue>>* Scenarios = nullptr;

	if(!Root.TryGetArrayField(TEXT("scenario_spatial_analysis"), Scenarios))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load spatial analysis"));
		return false;
	}

	for (const TSharedPtr<FJsonValue>& ScenarioValue : *Scenarios)
	{
		const TSharedPtr<FJsonObject>* ScenarioObject = nullptr;

		if (!ScenarioValue.IsValid() || !ScenarioValue->TryGetObject(ScenarioObject))
		{
			return false;
		}

		FScenarioVisualizationData ScenarioData;

		if (!(*ScenarioObject)->TryGetStringField(TEXT("scenario_name"), ScenarioData.ScenarioName))
		{
			return false;
		}

		const TSharedPtr<FJsonObject>* Segments = nullptr;
		if (!(*ScenarioObject)->TryGetObjectField(
		   TEXT("segments"), Segments))
		{
			return false;
		}

		const FJsonObject& SegmentsObject = **Segments;

		for (const auto& Pair : SegmentsObject.Values)
		{
			const TSharedPtr<FJsonObject>* SegmentObject = nullptr;

			if (!Pair.Value.IsValid() ||
				!Pair.Value->TryGetObject(SegmentObject))
			{
				continue;
			}

			int32 SegmentId = 0;

			if (!(*SegmentObject)->TryGetNumberField(
				TEXT("segment_id"), SegmentId))
			{
				continue;
			}

			const TSharedPtr<FJsonObject>* MetricStats = nullptr;

			if (!(*SegmentObject)->TryGetObjectField(
				TEXT("agg_metric_stats"), MetricStats))
			{
				continue;
			}

			const TSharedPtr<FJsonObject>* FrameTime = nullptr;

			if (!(*MetricStats)->TryGetObjectField(
				TEXT("FrameTime"), FrameTime))
			{
				continue;
			}

			double MeanFrameTime = 0.0;

			if (!(*FrameTime)->TryGetNumberField(
				TEXT("mean"), MeanFrameTime))
			{
				continue;
			}

			if (SegmentId < 0 ||
				!FMath::IsFinite(MeanFrameTime) ||
				MeanFrameTime <= 0.0)
			{
				continue;
			}

			ScenarioData.SegmentValues.Add(
				SegmentId, MeanFrameTime);
		}

		OutData.AbsoluteData.Add(MoveTemp(ScenarioData));
	}

	return !OutData.AbsoluteData.IsEmpty();
}

bool UVisualizerController::ParseComparisonData(const FJsonObject& Root, FVisualizationData& OutData)
{
    const TArray<TSharedPtr<FJsonValue>>* Comparisons = nullptr;

    if (!Root.TryGetArrayField(
        TEXT("spatial_comparisons"), Comparisons))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to load spatial comparisons"));
        return false;
    }

    for (const TSharedPtr<FJsonValue>& ComparisonValue : *Comparisons)
    {
        const TSharedPtr<FJsonObject>* ComparisonObject = nullptr;

        if (!ComparisonValue.IsValid() ||
            !ComparisonValue->TryGetObject(ComparisonObject))
        {
            return false;
        }

        FScenarioVisualizationData ScenarioData;

        if (!(*ComparisonObject)->TryGetStringField(
            TEXT("candidate_name"), ScenarioData.ScenarioName))
        {
            return false;
        }

        const TSharedPtr<FJsonObject>* Segments = nullptr;

        if (!(*ComparisonObject)->TryGetObjectField(
            TEXT("segments"), Segments))
        {
            return false;
        }

        const FJsonObject& SegmentsObject = **Segments;

        for (const auto& Pair : SegmentsObject.Values)
        {
            const TSharedPtr<FJsonObject>* SegmentObject = nullptr;

            if (!Pair.Value.IsValid() ||
                !Pair.Value->TryGetObject(SegmentObject))
            {
                continue;
            }

            int32 SegmentId = 0;

            if (!(*SegmentObject)->TryGetNumberField(
                TEXT("segment_id"), SegmentId))
            {
                continue;
            }

            const TSharedPtr<FJsonObject>* MetricComparisons = nullptr;

            if (!(*SegmentObject)->TryGetObjectField(
                TEXT("metric_comparisons"), MetricComparisons))
            {
                continue;
            }

            if (SegmentId < 0)
            {
                continue;
            }

            for (const TCHAR* MetricName : {TEXT("FrameTime"), TEXT("GPUTime")})
            {
                const TSharedPtr<FJsonObject>* Metric = nullptr;
                const TSharedPtr<FJsonObject>* Mean = nullptr;
                double DeltaPct = 0.0;
                if ((*MetricComparisons)->TryGetObjectField(MetricName, Metric) &&
                    (*Metric)->TryGetObjectField(TEXT("mean"), Mean) &&
                    (*Mean)->TryGetNumberField(TEXT("delta_pct"), DeltaPct) &&
                    FMath::IsFinite(DeltaPct))
                {
                    ScenarioData.MetricValues.FindOrAdd(FString(MetricName)).Add(SegmentId, DeltaPct);
                }
            }
        }

        OutData.ComparisonData.Add(MoveTemp(ScenarioData));
    }

    return true;
}

bool UVisualizerController::ValidateVisualizationData(const FVisualizationData& Data) const
{
	if (Data.AbsoluteData.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("Absolute data is empty"));
		return false;
	}

	TSet<FString> ScenarioNames;

	for (const FScenarioVisualizationData& Scenario : Data.AbsoluteData)
	{
		if (Scenario.ScenarioName.IsEmpty() ||
			ScenarioNames.Contains(Scenario.ScenarioName))
		{
			UE_LOG(LogTemp, Error, TEXT("Invalid or duplicate scenario name"));
			return false;
		}

		ScenarioNames.Add(Scenario.ScenarioName);

		if (Scenario.SegmentValues.IsEmpty())
		{
			UE_LOG(
				LogTemp, Warning,
				TEXT("Scenario has no valid segments: %s"),
				*Scenario.ScenarioName
			);
		}
	}

	if (!ScenarioNames.Contains(Data.BaselineName))
	{
		UE_LOG(LogTemp, Error, TEXT("Baseline scenario not found"));
		return false;
	}

	TSet<FString> CandidateNames;

	for (const FScenarioVisualizationData& Candidate : Data.ComparisonData)
	{
		if (!ScenarioNames.Contains(Candidate.ScenarioName) ||
			Candidate.ScenarioName == Data.BaselineName ||
			CandidateNames.Contains(Candidate.ScenarioName))
		{
			UE_LOG(
				LogTemp, Error,
				TEXT("Invalid comparison candidate: %s"),
				*Candidate.ScenarioName
			);

			return false;
		}

		CandidateNames.Add(Candidate.ScenarioName);

		if (Candidate.MetricValues.IsEmpty())
		{
			UE_LOG(
				LogTemp, Warning,
				TEXT("Candidate has no valid comparison segments: %s"),
				*Candidate.ScenarioName
			);
		}
	}

	return true;
}

bool UVisualizerController::CalculateSegmentTransform(
	const USplineComponent& Spline,
	int32 SegmentId,
	double SegmentSize,
	double Diameter,
	FTransform& OutTransform) const
{
	if (SegmentId < 0 || SegmentSize <= 0.0 || Diameter <= 0.0)
	{
		return false;
	}

	const float SplineLength = Spline.GetSplineLength();
	const float StartDistance = static_cast<float>(SegmentSize * SegmentId);

	if (StartDistance >= SplineLength)
	{
		return false;
	}

	const float EndDistance = FMath::Min(
		StartDistance + static_cast<float>(SegmentSize),
		SplineLength
	);

	const FVector StartLocation =
		Spline.GetLocationAtDistanceAlongSpline(
			StartDistance, ESplineCoordinateSpace::World);

	const FVector EndLocation =
		Spline.GetLocationAtDistanceAlongSpline(
			EndDistance, ESplineCoordinateSpace::World);

	const FVector CylinderCenter =
		(StartLocation + EndLocation) * 0.5;

	const FVector CylinderDirection =
		EndLocation - StartLocation;

	const double CylinderLength = CylinderDirection.Size();

	if (FMath::IsNearlyZero(CylinderLength))
	{
		return false;
	}

	const FQuat CylinderRotation =
		FRotationMatrix::MakeFromZ(CylinderDirection).ToQuat();

	const FVector Scale(
		Diameter / 100.0,
		Diameter / 100.0,
		CylinderLength / 100.0
	);

	OutTransform.SetLocation(CylinderCenter);
	OutTransform.SetRotation(CylinderRotation);
	OutTransform.SetScale3D(Scale);

	return true;
}

void UVisualizerController::ClearVisualization()
{
	if (ABenchmarkVisualizer* Actor = BenchmarkVisualizerActor.Get())
	{
		Actor->Destroy();
	}

	BenchmarkVisualizerActor.Reset();
}

ABenchmarkVisualizer* UVisualizerController::GetOrCreateBenchmarkVisualizer()
{
	if (!GEditor || GEditor->PlayWorld) return nullptr;
	
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World) return nullptr;

	if (ABenchmarkVisualizer* Actor = BenchmarkVisualizerActor.Get())
	{
		if (Actor->GetWorld() == World)
		{
			return Actor;
		}

		ClearVisualization();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.ObjectFlags |= RF_Transient;

	BenchmarkVisualizerActor = World->SpawnActor<ABenchmarkVisualizer>(ABenchmarkVisualizer::StaticClass(), FTransform::Identity, SpawnParams);

	if (!BenchmarkVisualizerActor.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to spawn benchmark visualizer"));
		return nullptr;
	}
	

	return BenchmarkVisualizerActor.Get();
}

FScenarioVisualizationData* UVisualizerController::FindScenarioData(const FString& ScenarioName,
	EVisualizationType Mode)
{
	TArray<FScenarioVisualizationData>& SourceData =
		Mode == EVisualizationType::Absolute
		? VisualizationData.AbsoluteData
		: VisualizationData.ComparisonData;

	return SourceData.FindByPredicate(
		[&ScenarioName](FScenarioVisualizationData& Data)
	{
		return Data.ScenarioName == ScenarioName;
	}
	);
}

bool UVisualizerController::GenerateVisualization(const USplineComponent& Spline, EVisualizationType Mode)
{
	if (Mode == EVisualizationType::Comparison)
	{
		if (VisualizationData.ComparisonData.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("The loaded analysis has no comparison scenarios."));
			return false;
		}

		return GenerateVisualization(Spline, VisualizationData.ComparisonData[0].ScenarioName, Mode);
	}

	return GenerateVisualization(Spline, VisualizationData.BaselineName, Mode);
}

bool UVisualizerController::GenerateVisualization(const USplineComponent& Spline, const FString& ScenarioName,
	EVisualizationType Mode, const FString& ComparisonMetric)
{
	const FScenarioVisualizationData* ScenarioData = FindScenarioData(ScenarioName, Mode);

	if (!ScenarioData || ScenarioData->ScenarioName.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("Scenario %s not found"), *ScenarioName);
		return false;
	}

	const TMap<int32, double>* SegmentValues = Mode == EVisualizationType::Comparison
		? ScenarioData->MetricValues.Find(ComparisonMetric)
		: &ScenarioData->SegmentValues;
	if (!SegmentValues || SegmentValues->IsEmpty())
	{
		ClearVisualization();
		UE_LOG(LogTemp, Warning, TEXT("No %s segment data is available for %s."),
			Mode == EVisualizationType::Comparison ? *ComparisonMetric : TEXT("FrameTime"), *ScenarioName);
		return false;
	}

	ABenchmarkVisualizer* Visualizer = GetOrCreateBenchmarkVisualizer();

	if (!IsValid(Visualizer))
	{
		return false;
	}

	Visualizer->ClearSegments();

	double Diameter = 500.0;
	int32 GeneratedCount = 0;
	// The largest overrun in this scenario defines the red end of the absolute color scale.
	double MaxOverBudgetMs = 0.0;
	if (Mode == EVisualizationType::Absolute)
	{
		for (const auto& Segment : *SegmentValues)
		{
			MaxOverBudgetMs = FMath::Max(MaxOverBudgetMs, Segment.Value - VisualizationData.FrameBudgetMs);
		}
	}


	for (const auto& Pair : *SegmentValues)
	{
		const int32 SegmentId = Pair.Key;

		FTransform SegmentTransform = FTransform::Identity;
		if (!CalculateSegmentTransform(Spline, SegmentId, VisualizationData.SegmentSize, Diameter, SegmentTransform))
		{
			continue;
		}
		
		const double PerformanceValue = Pair.Value;

		const FLinearColor SegmentColor =
			Mode == EVisualizationType::Absolute
			? CalculateAbsoluteColor(PerformanceValue, MaxOverBudgetMs)
			: CalculateComparisonColor(PerformanceValue);

		Visualizer->AddSegments(SegmentTransform,SegmentColor);

		++GeneratedCount;
	}

	UE_LOG(LogTemp, Display,
		TEXT("Generated %d / %d segments for %s"),
		GeneratedCount,
		SegmentValues->Num(),
		*ScenarioName);

	return GeneratedCount >0;
}

FLinearColor UVisualizerController::CalculateAbsoluteColor(double FrameTime, double MaxOverBudgetMs)
{
	const double OverBudgetMs = FrameTime - VisualizationData.FrameBudgetMs;
	if (OverBudgetMs <= 0.0 || MaxOverBudgetMs <= 0.0)
	{
		return FLinearColor::Green;
	}

	const float Alpha = static_cast<float>(
		FMath::Clamp(OverBudgetMs / MaxOverBudgetMs, 0.0, 1.0));

	return FLinearColor::LerpUsingHSV(FLinearColor::Green, FLinearColor::Red, Alpha);
}

FLinearColor UVisualizerController::CalculateComparisonColor(double DeltaPct)
{
	const double Threshold = VisualizationData.ThresholdPct;

	const FLinearColor NeutralColor(0.3f, 0.3f, 0.3f);

	const double AbsDelta = FMath::Abs(DeltaPct);

	if (AbsDelta <= Threshold)
	{
		return NeutralColor;
	}

	const double SaturationLimit = FMath::Max(
		10.0,
		Threshold + 1.0
	);

	const double Alpha = FMath::Clamp(
		(AbsDelta - Threshold) /
		(SaturationLimit - Threshold),
		0.0,
		1.0
	);

	const FLinearColor TargetColor =
		DeltaPct < 0.0
		? FLinearColor::Green
		: FLinearColor::Red;

	return FMath::Lerp(
		NeutralColor,
		TargetColor,
		FMath::Lerp(0.7f, 1.0f, static_cast<float>(Alpha))
	);
}

