// Copyright (c) 2026 Jin Park. All rights reserved.

#include "ReportController.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformProcess.h"

void UReportController::SetConfig(FBenchmarkReportConfig InConfig)
{
	Config = MoveTemp(InConfig);
}

void UReportController::SetSessionOutputDirectory(FString InOutputDirectory)
{
	if (Config.SessionOutputDirectory != InOutputDirectory)
	{
		Config.SessionOutputDirectory = MoveTemp(InOutputDirectory);
		ReporterStatus = EReporterStatus::NotReady;
	}
}

const FBenchmarkReportConfig& UReportController::GetConfig() const
{
	return Config;
}

void UReportController::RequestReport()
{
	if (IsReportInProgress() || Config.SessionOutputDirectory.IsEmpty()) return;
	
	// Use one snapshot for export and launch while the UI remains editable.
	const FBenchmarkReportConfig RequestedConfig = Config;
	const FConfigToExport& ConfigToExport = RequestedConfig.ExportConfig;
	
	UE_LOG(LogTemp, Display,
		TEXT("ConfigToExport: Metrics=[%s], BottleneckMetrics=[%s], StatKeys=[%s], FrameBudgetMs=%.4f, SegmentSize=%g, SpikeMultiplier=%g, ThresholdPercentage=%g, BaselineName=\"%s\""),
		*FString::Join(ConfigToExport.Metrics, TEXT(", ")),
		*FString::Join(ConfigToExport.BottleneckMetrics, TEXT(", ")),
		*FString::Join(ConfigToExport.StatKeys, TEXT(", ")),
		ConfigToExport.FrameBudgetMs,
		ConfigToExport.SegmentSize,
		ConfigToExport.SpikeMultiplier,
		ConfigToExport.ThresholdPercentage,
		*ConfigToExport.BaselineName);

	ReporterStatus = EReporterStatus::Generating;
	ReportRequested.Broadcast(RequestedConfig);
	
	FString OutputString;
	FString ConfigPath;

	if (!SerializeConfig(ConfigToExport, OutputString))
	{
		ReporterStatus = EReporterStatus::Failed;
		return;
	}

	if (!ExportJSONConfig(ConfigToExport, OutputString, RequestedConfig.SessionOutputDirectory,ConfigPath))
	{
		ReporterStatus = EReporterStatus::Failed;
		return;
	}

	if (!LaunchPythonAnalysis(RequestedConfig.SessionOutputDirectory, ConfigPath))
	{
		ReporterStatus = EReporterStatus::Failed;
		return;
	}
}

FOnBenchmarkReportRequested& UReportController::OnReportRequested()
{
	return ReportRequested;
}

void UReportController::Deinitialize()
{
	ShutDownPythonProcess();
	Super::Deinitialize();
}

bool UReportController::SerializeConfig(const FConfigToExport& Configuration, FString& OutString)
{
	TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	
	JsonObject->SetStringField(TEXT("baseline_name"), Configuration.BaselineName);
	JsonObject->SetNumberField(TEXT("frame_budget_ms"), Configuration.FrameBudgetMs);
	JsonObject->SetNumberField(TEXT("segment_size"), Configuration.SegmentSize);
	JsonObject->SetNumberField(TEXT("spike_multiplier"), Configuration.SpikeMultiplier);
	JsonObject->SetNumberField(TEXT("threshold_pct"), Configuration.ThresholdPercentage);
	
	TArray<TSharedPtr<FJsonValue>> Json_Metrics;
	for (const FString& Metric : Configuration.Metrics)
	{
		Json_Metrics.Add(MakeShared<FJsonValueString>(Metric));
	}
	TArray<TSharedPtr<FJsonValue>> Json_Bottleneck_Metrics;
	for (const FString& Bottleneck_Metric : Configuration.BottleneckMetrics)
	{
		Json_Bottleneck_Metrics.Add(MakeShared<FJsonValueString>(Bottleneck_Metric));
	}
	TArray<TSharedPtr<FJsonValue>> Json_StatKeys;
	for (const FString& StatKey : Configuration.StatKeys)
	{
		Json_StatKeys.Add(MakeShared<FJsonValueString>(StatKey));
	}
	JsonObject->SetArrayField(TEXT("metrics"), Json_Metrics);
	JsonObject->SetArrayField(TEXT("bottleneck_metrics"), Json_Bottleneck_Metrics);
	JsonObject->SetArrayField(TEXT("stat_keys"), Json_StatKeys);
	

	TSharedRef<TJsonWriter<>> Writer =
		TJsonWriterFactory<>::Create(&OutString);

	bool bSuccess = FJsonSerializer::Serialize(
		JsonObject.ToSharedRef(),
		Writer
	);

	return bSuccess;
}

bool UReportController::ExportJSONConfig(const FConfigToExport& Configuration, const FString& OutputString, const FString& SessionDirectory, FString& OutConfigPath)
{
	OutConfigPath = FPaths::Combine(SessionDirectory, TEXT("config.json"));
	bool bSaved = FFileHelper::SaveStringToFile(OutputString, *OutConfigPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	if (!bSaved)
	{
		UE_LOG(LogTemp, Error, TEXT("Failed To Saved Config"))
		return false;
	}

	UE_LOG(LogTemp, Display, TEXT("Successfully Saved Config"));
	return true;
}

bool UReportController::LaunchPythonAnalysis(const FString& SessionDirectory,  const FString& ConfigPath)
{
	const FString AnalyzerDirectory = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectDir(),TEXT("PerformanceAnalyzer")));

	const FString PythonExecutablePath = FPaths::Combine(AnalyzerDirectory,TEXT(".venv/Scripts/python.exe"));
	const FString ScriptPath = FPaths::Combine(AnalyzerDirectory,TEXT("main.py"));

	const FString Arguments = FString::Printf(
	TEXT("-u \"%s\" --session-dir \"%s\" --config \"%s\""), *ScriptPath, *SessionDirectory, *ConfigPath);

	const bool bPipeCreated = FPlatformProcess::CreatePipe(ReadPipe, WritePipe);

	if (!bPipeCreated)
	{
		CleanupPythonProcess();
		ReporterStatus = EReporterStatus::Failed;
		
		UE_LOG(LogTemp, Error, TEXT("Failed to create python output pipe"));
		return false;
	}

	PythonProcessHandle = FPlatformProcess::CreateProc(
	*PythonExecutablePath,
	*Arguments,
	false,
	true,
	true,
	nullptr,
	0,
	*AnalyzerDirectory,
	WritePipe);

	if (!PythonProcessHandle.IsValid())
	{
		CleanupPythonProcess();
		ReporterStatus = EReporterStatus::Failed;
		
		UE_LOG(LogTemp, Error, TEXT("Failed To Launch Python Analysis"))
		return false;
	}
	
	UE_LOG(LogTemp, Log, TEXT("Python Analysis Launched"))

	ActiveReportSessionDirectory = SessionDirectory;
	StartProcessMonitoring();
	
	return true;
}

void UReportController::StartProcessMonitoring()
{
	ProcessTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(
			this, &UReportController::MonitorPythonProcess),
			0.2f);
}

bool UReportController::MonitorPythonProcess(float DeltaTime)
{
	if (!PythonProcessHandle.IsValid())
	{
		return false;
	}
	
	ReadPythonOutput();
	
	if(FPlatformProcess::IsProcRunning(PythonProcessHandle))
	{
		return true;
	}
	
	ReadPythonOutput();
	
	int32 ReturnCode = 0;
	const bool bGotReturnCode = FPlatformProcess::GetProcReturnCode(PythonProcessHandle, &ReturnCode);
	// An older analysis can finish after the user has captured a new session.
	if (ActiveReportSessionDirectory == Config.SessionOutputDirectory)
	{
		ReporterStatus = bGotReturnCode && ReturnCode == 0
			? EReporterStatus::Completed
			: EReporterStatus::Failed;
	}

	if (!bGotReturnCode)
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to fetch return code"));
	}
	else if (ReturnCode == 0)
	{
		UE_LOG(LogTemp, Log, TEXT("Python analysis completed successfully"));
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("Python analysis exited with exit code : %d"), ReturnCode);
	}
	
	CleanupPythonProcess();
	ProcessTickerHandle.Reset();
	return false;
}

void UReportController::ReadPythonOutput()
{
	if (ReadPipe == nullptr) return;
	
	const FString PythonOutput = FPlatformProcess::ReadPipe(ReadPipe);
	if (!PythonOutput.IsEmpty())
	{
		UE_LOG(LogTemp, Log, TEXT("[Python] : %s"), *PythonOutput);
	}
}

void UReportController::CleanupPythonProcess()
{
	ActiveReportSessionDirectory.Reset();

	if (PythonProcessHandle.IsValid())
	{
		FPlatformProcess::CloseProc(PythonProcessHandle);
		PythonProcessHandle.Reset();
	}

	if (ReadPipe != nullptr || WritePipe != nullptr)
	{
		FPlatformProcess::ClosePipe(ReadPipe,WritePipe);

		ReadPipe = nullptr;
		WritePipe = nullptr;
	}
}

void UReportController::ShutDownPythonProcess()
{
	// Stop monitoring
	if (ProcessTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ProcessTickerHandle);
		ProcessTickerHandle.Reset();
	}

	// Terminate process if still running 
	if (PythonProcessHandle.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(PythonProcessHandle))
		{
			FPlatformProcess::TerminateProc(PythonProcessHandle, true);
		}
	}

	CleanupPythonProcess();
}
