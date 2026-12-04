#include "Benchmark_UI.h"

#include "BenchmarkController.h"
#include "BenchmarkReportSettings.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Editor.h"
#include "PropertyCustomizationHelpers.h"
#include "ReportController.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Framework/Docking/TabManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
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
				nullptr, TEXT("/Game/DA_BenchmarkReportPresets.DA_BenchmarkReportPresets"));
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
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBorder)
					.Padding(12.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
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
						.HAlign(HAlign_Left)
						[
							SNew(SButton)
							.Text(LOCTEXT("StartSession", "Start Benchmark Session"))
							.IsEnabled(this, &SBenchmarkPanel::CanStartSession)
							.OnClicked(this, &SBenchmarkPanel::StartSession)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 8.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock)
							.Text(this, &SBenchmarkPanel::GetSessionStatus)
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 8.0f, 0.0f, 0.0f)
				[
					SNew(SBorder)
					.Padding(12.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("ReportConfig", "Report Config"))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 8.0f, 0.0f, 0.0f)
						[
							SNew(SScrollBox)
							.Orientation(Orient_Horizontal)
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Bottom)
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
								+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 0.0f, 0.0f)
								[
									MakeNumberInput(LOCTEXT("TargetFPS", "Target FPS"), &SBenchmarkPanel::TargetFPS, 0.001f)
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 0.0f, 0.0f)
								[
									MakeNumberInput(LOCTEXT("SegmentSize", "Segment Size"), &SBenchmarkPanel::SegmentSize, 0.001f)
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 0.0f, 0.0f)
								[
									MakeNumberInput(LOCTEXT("SpikeMultiplier", "Spike Multiplier"), &SBenchmarkPanel::SpikeMultiplier, 0.0f)
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 0.0f, 0.0f)
								[
									MakeNumberInput(LOCTEXT("ThresholdPercentage", "Threshold Percentage"), &SBenchmarkPanel::ThresholdPercentage, 0.0f)
								]
							]
						]
					]
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				.Padding(0.0f, 8.0f, 0.0f, 0.0f)
				[
					SNew(SSplitter)
					.Orientation(Orient_Horizontal)
					+ SSplitter::Slot()
					.Value(0.35f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Left)
						[
							SNew(SButton)
							.Text(LOCTEXT("GenerateReport", "Generate Report"))
							.IsEnabled(this, &SBenchmarkPanel::CanGenerateReport)
							.OnClicked(this, &SBenchmarkPanel::GenerateReport)
						]
					]
					+ SSplitter::Slot()
					.Value(0.65f)
					[
						SNullWidget::NullWidget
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
				[
					SNew(STextBlock).Text(Label)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SNumericEntryBox<float>)
					.MinDesiredValueWidth(72.0f)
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