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

enum class EReporterStatus : uint8
{
	NotReady,
	Idle,
	Generating,
	Completed,
	Failed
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
	
	bool IsReportInProgress() const { return ReporterStatus == EReporterStatus::Generating || PythonProcessHandle.IsValid(); }
	EReporterStatus GetReportStatus() const { return ReporterStatus; }
	void SetReportStatus(EReporterStatus InReportStatus) { ReporterStatus = InReportStatus; };

	virtual void Deinitialize() override;

private:
	FBenchmarkReportConfig Config;
	FOnBenchmarkReportRequested ReportRequested;
	FProcHandle PythonProcessHandle;
	FString ActiveReportSessionDirectory;
	FTSTicker::FDelegateHandle ProcessTickerHandle;

	void* ReadPipe = nullptr;
	void* WritePipe = nullptr;

	EReporterStatus ReporterStatus = EReporterStatus::NotReady;
	
	bool SerializeConfig(const FConfigToExport& Configuration, FString& OutString);
	bool ExportJSONConfig(const FConfigToExport& Configuration, const FString& OutputString, const FString& SessionDirectory, FString& OutConfigPath);
	bool LaunchPythonAnalysis(const FString& SessionDirectory, const FString& ConfigPath);

	void StartProcessMonitoring();
	bool MonitorPythonProcess(float DeltaTime);

	void ReadPythonOutput();
	void CleanupPythonProcess();
	void ShutDownPythonProcess();
};
