#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BenchmarkReportSettings.generated.h"

USTRUCT(BlueprintType)
struct FReportConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metrics")
	TArray<FString> Metrics = {TEXT("FrameTime"), TEXT("GPUTime")};
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metrics")
	TArray<FString> BottleneckMetrics = {TEXT("FrameTime"), TEXT("GPUTime")};
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Metrics")
	TArray<FString> StatKeys = {TEXT("mean"), TEXT("median"), TEXT("p95"), TEXT("p99"), TEXT("max")};
};

USTRUCT(BlueprintType)
struct FConfigPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PresetName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FReportConfig ReportConfig;
};

// Named presets supply the metric and statistic lists shown in the report settings.
UCLASS(BlueprintType)
class AUTOMATEDPROFILEREDITOR_API UBenchmarkReportSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ReportPreset")
	TArray<FConfigPreset> ConfigPresets = {};
};