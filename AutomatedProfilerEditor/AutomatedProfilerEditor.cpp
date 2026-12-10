// Copyright (c) 2026 Jin Park. All rights reserved.

#include "AutomatedProfilerEditor.h"
#include "Private/Benchmark_UI.h"
#include "Modules/ModuleManager.h"

class FAutomatedProfilerEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Register the toolbar and tab once for the editor module's lifetime.
		Benchmark_UI::Register();
	}

	virtual void ShutdownModule() override
	{
		Benchmark_UI::Unregister();
	}
};

IMPLEMENT_MODULE(FAutomatedProfilerEditorModule, AutomatedProfilerEditor)