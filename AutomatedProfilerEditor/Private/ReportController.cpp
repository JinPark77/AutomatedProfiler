#include "ReportController.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformProcess.h"
#include "Runtime/Datasmith/CADKernel/Base/Public/Core/Types.h"

void UReportController::SetConfig(FBenchmarkReportConfig InConfig)
{
	Config = MoveTemp(InConfig);
}

void UReportController::SetSessionOutputDirectory(FString InOutputDirectory)
{
	SessionOutputDirectory = MoveTemp(InOutputDirectory);
}

const FBenchmarkReportConfig& UReportController::GetConfig() const
{
	return Config;
}

void UReportController::RequestReport()
{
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

	ReportRequested.Broadcast(RequestedConfig);
	
	FString OutputString;
	FString ConfigPath;
	if (SerializeConfig(ConfigToExport, OutputString))
	{
		if (ExportJSONConfig(ConfigToExport, OutputString, SessionOutputDirectory, ConfigPath))
		{
			LaunchPythonAnalysis(SessionOutputDirectory, ConfigPath);
		}
	}
}

FOnBenchmarkReportRequested& UReportController::OnReportRequested()
{
	return ReportRequested;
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
	if (PythonProcessHandle.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(PythonProcessHandle))
		{
			UE_LOG(LogTemp,Warning, TEXT("Python analysis is already running"))
			return false;
		}

		FPlatformProcess::CloseProc(PythonProcessHandle);
		PythonProcessHandle.Reset();
	}
	
	const FString AnalyzerDirectory = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectDir(),TEXT("PerformanceAnalyzer")));

	const FString PythonExecutablePath = FPaths::Combine(AnalyzerDirectory,TEXT(".venv/Scripts/python.exe"));
	const FString ScriptPath = FPaths::Combine(AnalyzerDirectory,TEXT("main.py"));

	const FString Arguments = FString::Printf(
	TEXT("\"%s\" --session-dir \"%s\" --config \"%s\""), *ScriptPath, *SessionDirectory, *ConfigPath);

	PythonProcessHandle = FPlatformProcess::CreateProc(
	*PythonExecutablePath,
	*Arguments,
	false,
	true,
	true,
	nullptr,
	0,
	*AnalyzerDirectory,
	nullptr);

	if (!PythonProcessHandle.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("Failed To Launch Python Analysis"))
		return false;
	}
	
	UE_LOG(LogTemp, Log, TEXT("Python Analysis Launched"))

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
	if(FPlatformProcess::IsProcRunning(PythonProcessHandle))
	{
		return true;
	}

	int32 ReturnCode = 0;
	const bool bGotReturnCode = FPlatformProcess::GetProcReturnCode(PythonProcessHandle, &ReturnCode);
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
	
	return false;
}
