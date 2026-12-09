#include "Benchmark_UI.h"

#include "BenchmarkController.h"
#include "BenchmarkReportSettings.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SNullWidget.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Misc/Paths.h"
#include "PropertyCustomizationHelpers.h"
#include "ReportController.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Framework/Docking/TabManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "VisualizerController.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "Benchmark_UI"

namespace
{
	const FName BenchmarkTabId(TEXT("AutomatedProfiler.Benchmark"));
	FDelegateHandle ToolbarStartupHandle;

	class SBenchmarkPanel : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SBenchmarkPanel) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&)
		{
			const UBenchmarkReportSettings* Presets = LoadObject<UBenchmarkReportSettings>(
				nullptr, TEXT("/Game/AutomatedBenchmark/DA_BenchmarkReportPresets.DA_BenchmarkReportPresets"));
			if (Presets)
			{
				for (const FConfigPreset& Preset : Presets->ConfigPresets)
				{
					PresetOptions.Add(MakeShared<FConfigPreset>(Preset));
				}
			}

			if (!PresetOptions.IsEmpty())
			{
				SelectedPreset = PresetOptions[0];
			}
			UpdateExportConfig();

			ChildSlot
			.Padding(16.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SBorder)
						.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
						.Padding(12.0f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(STextBlock)
								.Text(LOCTEXT("BenchmarkSection", "Benchmark"))
								.Font(FAppStyle::GetFontStyle("DetailsView.CategoryFontStyle"))
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.0f, 8.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("ProfilerLabel", "Profiler Actor"))
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.0f, 4.0f, 0.0f, 12.0f)
							[
								SNew(SObjectPropertyEntryBox)
								.AllowedClass(AAutoProfiler::StaticClass())
								.ObjectPath(this, &SBenchmarkPanel::GetProfilerPath)
								.OnShouldFilterActor_Lambda([](const AActor* Actor)
								{
									return Actor && GEditor && Actor->GetWorld() == GEditor->GetEditorWorldContext().World();
								})
								.OnObjectChanged(this, &SBenchmarkPanel::SelectProfiler)
								.IsEnabled(this, &SBenchmarkPanel::CanEditInputs)
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.FillWidth(1.0f)
								[
									SNullWidget::NullWidget
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot()
									.AutoWidth()
									.Padding(0.0f, 0.0f, 8.0f, 0.0f)
									[
										SNew(SButton)
										.HAlign(HAlign_Center)
										.Text(LOCTEXT("TestCamera", "Test Camera"))
										.IsEnabled(this, &SBenchmarkPanel::CanStartSession)
										.OnClicked(this, &SBenchmarkPanel::TestCamera)
									]
									+ SHorizontalBox::Slot()
									.AutoWidth()
									[
										SNew(SButton)
										.HAlign(HAlign_Center)
										.Text(LOCTEXT("StartSession", "Start Benchmark Session"))
										.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("PrimaryButton"))
										.IsEnabled(this, &SBenchmarkPanel::CanStartSession)
										.OnClicked(this, &SBenchmarkPanel::StartSession)
									]
								]
								+ SHorizontalBox::Slot()
								.FillWidth(1.0f)
								.VAlign(VAlign_Center)
								.Padding(8.0f, 0.0f, 0.0f, 0.0f)
								[
									SNew(STextBlock)
									.Text(this, &SBenchmarkPanel::GetSessionStatus)
									.Justification(ETextJustify::Right)
									.AutoWrapText(true)
								]
							]
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 12.0f, 0.0f, 0.0f)
					[
						SNew(SBorder)
						.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
						.Padding(12.0f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.FillWidth(1.0f)
								.VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Text(LOCTEXT("ReportConfig", "Report Config"))
									.Font(FAppStyle::GetFontStyle("DetailsView.CategoryFontStyle"))
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Center)
								.Padding(8.0f, 0.0f, 6.0f, 0.0f)
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("\u25CF")))
									.ColorAndOpacity(this, &SBenchmarkPanel::GetReportStatusColor)
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Text(this, &SBenchmarkPanel::GetReportStatusText)
								]
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.0f, 8.0f, 0.0f, 0.0f)
							[
								SNew(SWrapBox)
								.UseAllottedSize(true)
								.InnerSlotPadding(FVector2D(8.0, 8.0))
								+ SWrapBox::Slot()
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(0.0f, 0.0f, 0.0f, 4.0f)
									[
										SNew(STextBlock)
										.Text(LOCTEXT("ReportPreset", "Preset"))
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SNew(SComboBox<TSharedPtr<FConfigPreset>>)
										.OptionsSource(&PresetOptions)
										.InitiallySelectedItem(SelectedPreset)
										.IsEnabled(!PresetOptions.IsEmpty())
										.OnGenerateWidget_Lambda([](TSharedPtr<FConfigPreset> Preset)
										{
											return SNew(STextBlock).Text(FText::FromString(Preset->PresetName));
										})
										.OnSelectionChanged_Lambda([this](TSharedPtr<FConfigPreset> Preset, ESelectInfo::Type)
										{
											SelectedPreset = MoveTemp(Preset);
											UpdateExportConfig();
										})
										[
											SNew(STextBlock)
											.Text_Lambda([this]()
											{
												return SelectedPreset ? FText::FromString(SelectedPreset->PresetName)
													: LOCTEXT("NoPresets", "No report presets found");
											})
										]
									]
								]
								+ SWrapBox::Slot()
								[
									MakeNumberInput(LOCTEXT("TargetFPS", "Target FPS"), &SBenchmarkPanel::TargetFPS, 0.001f)
								]
								+ SWrapBox::Slot()
								[
									MakeNumberInput(LOCTEXT("SegmentSize", "Segment Size (cm)"), &SBenchmarkPanel::SegmentSize, 0.001f)
								]
								+ SWrapBox::Slot()
								[
									MakeNumberInput(LOCTEXT("SpikeMultiplier", "Spike Multiplier"), &SBenchmarkPanel::SpikeMultiplier, 0.0f)
								]
								+ SWrapBox::Slot()
								[
									MakeNumberInput(LOCTEXT("ThresholdPercentage", "Threshold (%)"), &SBenchmarkPanel::ThresholdPercentage, 0.0f)
								]
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							.Padding(0.0f, 8.0f, 0.0f, 0.0f)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.Text(LOCTEXT("GenerateReport", "Generate Report"))
								.IsEnabled(this, &SBenchmarkPanel::CanGenerateReport)
								.OnClicked(this, &SBenchmarkPanel::GenerateReport)
							]
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 12.0f, 0.0f, 0.0f)
					[
						SNew(SBorder)
						.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
						.Padding(12.0f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.0f, 0.0f, 0.0f, 8.0f)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("VisualizationSection", "Visualization"))
								.Font(FAppStyle::GetFontStyle("DetailsView.CategoryFontStyle"))
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.0f, 0.0f, 0.0f, 8.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Center)
								.Padding(0.0f, 0.0f, 8.0f, 0.0f)
								[
									SNew(STextBlock)
									.Text(LOCTEXT("VisualizationMode", "Visualization Mode :"))
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								[
									SNew(SComboBox<TSharedPtr<EVisualizationType>>)
									.OptionsSource(&VisualizationModes)
									.InitiallySelectedItem(VisualizationModes[0])
									.OnGenerateWidget_Lambda([](TSharedPtr<EVisualizationType> Mode)
									{
										return SNew(STextBlock).Text(GetVisualizationModeLabel(*Mode));
									})
									.OnSelectionChanged_Lambda([this](TSharedPtr<EVisualizationType> Mode, ESelectInfo::Type)
									{
										if (Mode && *Mode != VisualizationMode)
										{
											VisualizationMode = *Mode;
											RefreshVisualizationScenarios();
											UpdateVisualization();
										}
									})
									[
										SNew(STextBlock)
										.Text_Lambda([this]() { return GetVisualizationModeLabel(VisualizationMode); })
									]
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Center)
								.Padding(8.0f, 0.0f, 6.0f, 0.0f)
								[
									SNew(STextBlock)
									.Text(LOCTEXT("VisualizationScenario", "Scenario:"))
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								[
									SAssignNew(VisualizationScenarioCombo, SComboBox<TSharedPtr<FString>>)
									.OptionsSource(&VisualizationScenarios)
									.IsEnabled(this, &SBenchmarkPanel::CanVisualizeAnalysis)
									.OnComboBoxOpening_Lambda([this]() { RefreshVisualizationScenarios(); })
									.OnGenerateWidget_Lambda([](TSharedPtr<FString> Scenario)
									{
										return SNew(STextBlock).Text(FText::FromString(*Scenario));
									})
									.OnSelectionChanged_Lambda([this](TSharedPtr<FString> Scenario, ESelectInfo::Type)
									{
										SelectedVisualizationScenario = MoveTemp(Scenario);
										if (!bRefreshingVisualizationScenarios && SelectedVisualizationScenario)
										{
											UpdateVisualization();
										}
									})
									[
										SNew(STextBlock)
										.Text_Lambda([this]()
										{
											return SelectedVisualizationScenario
												? FText::FromString(*SelectedVisualizationScenario)
												: LOCTEXT("SelectVisualizationScenario", "Select Scenario");
										})
									]
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Center)
								.Padding(8.0f, 0.0f, 6.0f, 0.0f)
								[
									SNew(STextBlock)
									.Text(LOCTEXT("ComparisonMetric", "Metric:"))
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								[
									SNew(SComboBox<TSharedPtr<FString>>)
									.OptionsSource(&ComparisonMetrics)
									.InitiallySelectedItem(SelectedComparisonMetric)
									.IsEnabled_Lambda([this]() { return VisualizationMode == EVisualizationType::Comparison; })
									.OnGenerateWidget_Lambda([](TSharedPtr<FString> Metric)
									{
										return SNew(STextBlock).Text(FText::FromString(*Metric));
									})
									.OnSelectionChanged_Lambda([this](TSharedPtr<FString> Metric, ESelectInfo::Type)
									{
										if (Metric && Metric != SelectedComparisonMetric)
										{
											SelectedComparisonMetric = MoveTemp(Metric);
											UpdateVisualization();
										}
									})
									[
										SNew(STextBlock)
										.Text_Lambda([this]() { return FText::FromString(*SelectedComparisonMetric); })
									]
								]
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							.Padding(0.0f, 0.0f, 0.0f, 8.0f)
							[
								SNew(STextBlock)
								.Text(this, &SBenchmarkPanel::GetComparisonSummary)
								.Visibility_Lambda([this]()
								{
									return GetComparisonSummary().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible;
								})
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.Text(LOCTEXT("VisualizeAnalysis", "Visualize Analysis"))
								.IsEnabled(this, &SBenchmarkPanel::CanVisualizeAnalysis)
								.OnClicked(this, &SBenchmarkPanel::VisualizeAnalysis)
							]
						]
					]
				]
			];
		}

		void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
		{
			SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

			UReportController* ReportController = GEditor ? GEditor->GetEditorSubsystem<UReportController>() : nullptr;
			if (!ReportController)
			{
				return;
			}

			const EReporterStatus Status = ReportController->GetReportStatus();
			if (Status == EReporterStatus::NotReady || Status == EReporterStatus::Idle)
			{
				const EReporterStatus Readiness = HasReportInputs() ? EReporterStatus::Idle : EReporterStatus::NotReady;
				if (Status != Readiness)
				{
					ReportController->SetReportStatus(Readiness);
				}
			}
		}
	private:
		TSharedRef<SWidget> MakeNumberInput(const FText& Label, float SBenchmarkPanel::* Field, float Minimum)
		{
			const auto UpdateValue = [this, Field, Minimum](float Value)
			{
				this->*Field = FMath::Max(Value, Minimum);
				UpdateExportConfig();
			};

			return SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(STextBlock).Text(Label)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SNumericEntryBox<float>)
					.MinDesiredValueWidth(100.0f)
					.MinValue(Minimum)
					.Value_Lambda([this, Field]() -> TOptional<float> { return this->*Field; })
					.OnValueChanged_Lambda(UpdateValue)
					.OnValueCommitted_Lambda([UpdateValue](float Value, ETextCommit::Type) { UpdateValue(Value); })
				];
		}

		void UpdateExportConfig()
		{
			if (UReportController* ReportController = GEditor ? GEditor->GetEditorSubsystem<UReportController>() : nullptr)
			{
				FBenchmarkReportConfig Config = ReportController->GetConfig();
				FConfigToExport& ExportConfig = Config.ExportConfig;
				if (SelectedPreset)
				{
					const FReportConfig& Preset = SelectedPreset->ReportConfig;
					ExportConfig.Metrics = Preset.Metrics;
					ExportConfig.BottleneckMetrics = Preset.BottleneckMetrics;
					ExportConfig.StatKeys = Preset.StatKeys;
				}
				ExportConfig.FrameBudgetMs = 1000.0f / TargetFPS;
				ExportConfig.SegmentSize = SegmentSize;
				ExportConfig.SpikeMultiplier = SpikeMultiplier;
				ExportConfig.ThresholdPercentage = ThresholdPercentage;
				ReportController->SetConfig(MoveTemp(Config));
			}
		}

		static UBenchmarkController* GetController()
		{
			return GEditor ? GEditor->GetEditorSubsystem<UBenchmarkController>() : nullptr;
		}

		FString GetProfilerPath() const
		{
			return SelectedProfiler.IsValid() ? SelectedProfiler->GetPathName() : FString();
		}

		void SelectProfiler(const FAssetData& AssetData)
		{
			SelectedProfiler = Cast<AAutoProfiler>(AssetData.GetAsset());
		}

		bool CanEditInputs() const
		{
			const UBenchmarkController* Controller = GetController();
			return Controller && !Controller->bIsBenchmarkSessionRunning && !GEditor->IsPlaySessionInProgress();
		}

		bool CanStartSession() const
		{
			const AAutoProfiler* Profiler = SelectedProfiler.Get();
			return CanEditInputs() && Profiler
				&& Profiler->GetWorld() == GEditor->GetEditorWorldContext().World()
				&& !Profiler->Scenarios.IsEmpty();
		}

		FReply TestCamera()
		{
			if (CanStartSession())
			{
				GetController()->StartCameraTest(SelectedProfiler.Get());
			}
			return FReply::Handled();
		}

		FReply StartSession()
		{
			if (CanStartSession())
			{
				AAutoProfiler* Profiler = SelectedProfiler.Get();
				UBenchmarkController* Controller = GetController();
				Controller->StartBenchmarkSession(Profiler);

				if (Controller->bIsBenchmarkSessionRunning)
				{
					if (UReportController* ReportController = GEditor->GetEditorSubsystem<UReportController>())
					{
						FBenchmarkReportConfig Config = ReportController->GetConfig();
						Config.ExportConfig.BaselineName = Profiler->Scenarios[0].ScenarioName;
						ReportController->SetConfig(MoveTemp(Config));
					}
				}
			}
			return FReply::Handled();
		}

		bool HasReportInputs() const
		{
			if (!CanEditInputs() || !SelectedPreset.IsValid())
			{
				return false;
			}

			const UReportController* ReportController = GEditor->GetEditorSubsystem<UReportController>();
			return ReportController && !ReportController->GetConfig().SessionOutputDirectory.IsEmpty();
		}
		EReporterStatus GetReporterStatus() const
		{
			const UReportController* Reporter = GEditor ? GEditor->GetEditorSubsystem<UReportController>() : nullptr;
			return Reporter ? Reporter->GetReportStatus() : EReporterStatus::NotReady;
		}

		FSlateColor GetReportStatusColor() const
		{
			switch (GetReporterStatus())
			{
			case EReporterStatus::Idle:
			case EReporterStatus::Generating:
				return FSlateColor(FLinearColor::White);
			case EReporterStatus::Completed:
				return FSlateColor(FLinearColor::Green);
			case EReporterStatus::Failed:
				return FSlateColor(FLinearColor::Red);
			default:
				return FSlateColor(FLinearColor::Gray);
			}
		}

		FText GetReportStatusText() const
		{
			switch (GetReporterStatus())
			{
			case EReporterStatus::Idle:
				return LOCTEXT("ReportReady", "Session data ready");
			case EReporterStatus::Generating:
				return LOCTEXT("ReportGenerating", "Generating report");
			case EReporterStatus::Completed:
				return LOCTEXT("ReportCompleted", "Report generated");
			case EReporterStatus::Failed:
				return LOCTEXT("ReportFailed", "Report generation failed");
			default:
				return LOCTEXT("ReportNotReady", "Session data not ready");
			}
		}

		bool CanGenerateReport() const
		{
			if (!HasReportInputs())
			{
				return false;
			}

			const UReportController* ReportController =
				GEditor->GetEditorSubsystem<UReportController>();

			return ReportController
				&& ReportController->GetReportStatus() != EReporterStatus::Generating;
		}

		FReply GenerateReport()
		{
			if (CanGenerateReport())
			{
				UReportController* ReportController = GEditor->GetEditorSubsystem<UReportController>();
				ReportController->RequestReport();
			}
			return FReply::Handled();
		}

		FText GetSessionStatus() const
		{
			const UBenchmarkController* Controller = GetController();
			if (Controller && Controller->bIsBenchmarkSessionRunning)
			{
				return FText::Format(LOCTEXT("RunProgress", "Run {0} of {1}"),
					FMath::Min(Controller->CurrentRunIndex + 1, Controller->TotalRuns), Controller->TotalRuns);
			}

			if (SelectedProfiler.IsValid() && SelectedProfiler->Scenarios.IsEmpty())
			{
				return LOCTEXT("NoScenarios", "Add a scenario to the selected profiler actor.");
			}
			return FText::GetEmpty();
		}

		FText GetComparisonSummary() const
		{
			if (VisualizationMode != EVisualizationType::Comparison || !SelectedVisualizationScenario || !CanVisualizeAnalysis())
			{
				return FText::GetEmpty();
			}

			const UReportController* Reporter = GEditor->GetEditorSubsystem<UReportController>();
			const FString& BaselineName = Reporter->GetConfig().ExportConfig.BaselineName;
			return BaselineName.IsEmpty() ? FText::GetEmpty()
				: FText::Format(LOCTEXT("ComparisonSummary", "{0} vs {1}"),
					FText::FromString(*SelectedVisualizationScenario), FText::FromString(BaselineName));
		}

		static FText GetVisualizationModeLabel(EVisualizationType Mode)
		{
			return Mode == EVisualizationType::Comparison
				? LOCTEXT("ComparisonMode", "Comparison")
				: LOCTEXT("AbsoluteMode", "Absolute");
		}

		bool CanVisualizeAnalysis() const
		{
			const UReportController* ReportController = GEditor ? GEditor->GetEditorSubsystem<UReportController>() : nullptr;
			return ReportController && ReportController->GetReportStatus() == EReporterStatus::Completed;
		}

		bool RefreshVisualizationScenarios()
		{
			const FString PreviousScenario = SelectedVisualizationScenario ? *SelectedVisualizationScenario : FString();
			VisualizationScenarios.Reset();
			UVisualizerController* Visualizer = GEditor ? GEditor->GetEditorSubsystem<UVisualizerController>() : nullptr;
			if (Visualizer && CanVisualizeAnalysis())
			{
				const UReportController* Reporter = GEditor->GetEditorSubsystem<UReportController>();
				const FString AnalysisPath = FPaths::Combine(
					Reporter->GetConfig().SessionOutputDirectory, TEXT("analysis"), TEXT("session_analysis.json"));
				if (Visualizer->LoadAnalysisData(AnalysisPath))
				{
					for (const FString& Name : Visualizer->GetScenarioNames(VisualizationMode))
					{
						VisualizationScenarios.Add(MakeShared<FString>(Name));
					}
				}
			}

			const TSharedPtr<FString>* PreviousOption = VisualizationScenarios.FindByPredicate(
				[&PreviousScenario](const TSharedPtr<FString>& Name) { return *Name == PreviousScenario; });
			SelectedVisualizationScenario = PreviousOption ? *PreviousOption
				: (VisualizationScenarios.IsEmpty() ? nullptr : VisualizationScenarios[0]);

			if (VisualizationScenarioCombo)
			{
				TGuardValue<bool> RefreshGuard(bRefreshingVisualizationScenarios, true);
				VisualizationScenarioCombo->RefreshOptions();
				VisualizationScenarioCombo->SetSelectedItem(SelectedVisualizationScenario);
			}
			return SelectedVisualizationScenario.IsValid();
		}

		FReply VisualizeAnalysis()
		{
			RefreshVisualizationScenarios();
			UpdateVisualization();
			return FReply::Handled();
		}

		void UpdateVisualization()
		{
			if (!CanVisualizeAnalysis())
			{
				return;
			}

			const AAutoProfiler* Profiler = SelectedProfiler.Get();
			if (!CanEditInputs() || !Profiler
				|| Profiler->GetWorld() != GEditor->GetEditorWorldContext().World())
			{
				UE_LOG(LogTemp, Warning, TEXT("Select a profiler in the editor world and stop PIE before visualizing."));
				return;
			}

			const USplineComponent* Spline = Profiler->FindComponentByClass<USplineComponent>();
			UVisualizerController* Visualizer = GEditor->GetEditorSubsystem<UVisualizerController>();
			if (!IsValid(Spline) || !Visualizer)
			{
				UE_LOG(LogTemp, Warning, TEXT("Visualization requires a spline and VisualizerController."));
				return;
			}

			if (SelectedVisualizationScenario)
			{
				Visualizer->GenerateVisualization(*Spline, *SelectedVisualizationScenario, VisualizationMode, *SelectedComparisonMetric);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("No scenarios are available for the selected visualization mode."));
			}

		}

		TArray<TSharedPtr<EVisualizationType>> VisualizationModes = {
			MakeShared<EVisualizationType>(EVisualizationType::Absolute),
			MakeShared<EVisualizationType>(EVisualizationType::Comparison)
		};
		EVisualizationType VisualizationMode = EVisualizationType::Absolute;
		TArray<TSharedPtr<FString>> VisualizationScenarios;
		TSharedPtr<FString> SelectedVisualizationScenario;
		TSharedPtr<SComboBox<TSharedPtr<FString>>> VisualizationScenarioCombo;
		bool bRefreshingVisualizationScenarios = false;
		TArray<TSharedPtr<FString>> ComparisonMetrics = {
			MakeShared<FString>(TEXT("FrameTime")),
			MakeShared<FString>(TEXT("GPUTime"))
		};
		TSharedPtr<FString> SelectedComparisonMetric = ComparisonMetrics[0];

		TArray<TSharedPtr<FConfigPreset>> PresetOptions;
		TSharedPtr<FConfigPreset> SelectedPreset;
		float TargetFPS = 60.0f;
		float SegmentSize = 50.0f;
		float SpikeMultiplier = 2.0f;
		float ThresholdPercentage = 5.0f;

		TWeakObjectPtr<AAutoProfiler> SelectedProfiler;
	};
	void RegisterToolbar()
	{
		FToolMenuOwnerScoped OwnerScope(BenchmarkTabId);
		UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User");
		FToolMenuSection& Section = Toolbar->FindOrAddSection("AutomatedProfiler");
		Section.AddEntry(FToolMenuEntry::InitToolBarButton(
			BenchmarkTabId,
			FUIAction(FExecuteAction::CreateLambda([]()
			{
				FGlobalTabmanager::Get()->TryInvokeTab(BenchmarkTabId);
			})),
			LOCTEXT("ButtonLabel", "Benchmark"),
			LOCTEXT("ButtonTooltip", "Open the Benchmark tab"),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Settings")));
	}
}

void Benchmark_UI::Register()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		BenchmarkTabId, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
		{
			return SNew(SDockTab)
				.TabRole(ETabRole::NomadTab)
				[
					SNew(SBenchmarkPanel)
				];
		}))
		.SetDisplayName(LOCTEXT("TabLabel", "Benchmark"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	ToolbarStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterToolbar));
}

void Benchmark_UI::Unregister()
{
	UToolMenus::UnRegisterStartupCallback(ToolbarStartupHandle);
	UToolMenus::UnregisterOwner(BenchmarkTabId);
	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(BenchmarkTabId);
}

#undef LOCTEXT_NAMESPACE