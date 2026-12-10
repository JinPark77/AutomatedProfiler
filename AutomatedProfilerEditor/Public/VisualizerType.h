#pragma once

#include "CoreMinimal.h"

struct FScenarioVisualizationData
{
	FString ScenarioName;
	
	TMap<int32, double> SegmentValues;
	TMap<FString,TMap<int32, double>> MetricValues;
};

struct FVisualizationData
{
	FString BaselineName;

	double SegmentSize = 0.0;
	double FrameBudgetMs = 0.0;
	double ThresholdPct = 0.0;

	TArray<FScenarioVisualizationData> AbsoluteData;
	TArray<FScenarioVisualizationData> ComparisonData;
};

enum class EVisualizationType : uint8
{
	Absolute,
	Comparison
};