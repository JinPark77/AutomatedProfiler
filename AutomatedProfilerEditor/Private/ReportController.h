#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "ReportController.generated.h"

struct FConfigToExport
{
	TArray<FString> Metrics;
	TArray<FString> BottleneckMetrics;
	TArray<FString> StatKeys;
	float FrameBudgetMs = 1000.0f / 60.0f;
	float SegmentSize = 50.0f;
	float SpikeMultiplier = 2.0f;
	float ThresholdPercentage = 5.0f;
	FString BaselineName = TEXT("");
};

struct FBenchmarkReportConfig
{
	FString SessionOutputDirectory;
	FConfigToExport ExportConfig;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBenchmarkReportRequested, const FBenchmarkReportConfig&);

UCLASS()
class UReportController : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	void SetConfig(FBenchmarkReportConfig InConfig);
	void SetSessionOutputDirectory(FString InOutputDirectory);
	const FBenchmarkReportConfig& GetConfig() const;
	void RequestReport();
	FOnBenchmarkReportRequested& OnReportRequested();

private:
	FBenchmarkReportConfig Config;
	FOnBenchmarkReportRequested ReportRequested;
	FString SessionOutputDirectory;
	FProcHandle PythonProcessHandle;
	FTSTicker::FDelegateHandle ProcessTickerHandle;
	
	bool SerializeConfig(const FConfigToExport& Configuration, FString& OutString);
	bool ExportJSONConfig(const FConfigToExport& Configuration, const FString& OutputString, const FString& SessionDirectory, FString& OutConfigPath);
	bool LaunchPythonAnalysis(const FString& SessionDirectory, const FString& ConfigPath);

	void StartProcessMonitoring();
	bool MonitorPythonProcess(float DeltaTime);
};
