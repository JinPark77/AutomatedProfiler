#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "VisualizerType.h"
#include "Components/SplineComponent.h"
#include "VisualizerController.generated.h"

class ABenchmarkVisualizer;

UCLASS()
class AUTOMATEDPROFILEREDITOR_API UVisualizerController : public UEditorSubsystem
{
	GENERATED_BODY()
public:
	bool LoadAnalysisData(const FString& FilePath);
	TArray<FString> GetScenarioNames(EVisualizationType Mode) const;
	bool ParseConfig(const FJsonObject& Root, FVisualizationData& OutData);
	bool ParseAbsoluteData(const FJsonObject& Root, FVisualizationData& OutData);
	bool ParseComparisonData(const FJsonObject& Root, FVisualizationData& OutData);
	bool ValidateVisualizationData(const FVisualizationData& Data) const;

	bool CalculateSegmentTransform(const USplineComponent& Spline, int32 SegmentId, double SegmentSize, double Diameter, FTransform& OutTransform) const;

	void ClearVisualization();
	ABenchmarkVisualizer* GetOrCreateBenchmarkVisualizer();
	bool GenerateVisualization(const USplineComponent& Spline, EVisualizationType Mode);
	bool GenerateVisualization(const USplineComponent& Spline, const FString& ScenarioName, EVisualizationType Mode, const FString& ComparisonMetric = TEXT("FrameTime"));

	FLinearColor CalculateAbsoluteColor(double FrameTime, double MaxOverBudgetMs);
	FLinearColor CalculateComparisonColor(double DeltaPct);
private:
	FVisualizationData VisualizationData;

	FScenarioVisualizationData* FindScenarioData(const FString& ScenarioName, EVisualizationType Mode);
	// The actor belongs to its level. A strong reference would keep the old world alive during map changes.
	UPROPERTY(Transient)
	TWeakObjectPtr<ABenchmarkVisualizer> BenchmarkVisualizerActor;



	
};