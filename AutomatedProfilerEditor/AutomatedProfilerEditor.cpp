// Fill out your copyright notice in the Description page of Project Settings.

#include "AutomatedProfilerEditor.h"
#include "Private/Benchmark_UI.h"
#include "Modules/ModuleManager.h"

class FAutomatedProfilerEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Benchmark_UI::Register();
	}

	virtual void ShutdownModule() override
	{
		Benchmark_UI::Unregister();
	}
};

IMPLEMENT_MODULE(FAutomatedProfilerEditorModule, AutomatedProfilerEditor)