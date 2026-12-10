# Unreal Automated Benchmark

A C++-based Unreal Engine tool for automated performance benchmarking, scenario-based profiling, and spatial performance visualization.

## Overview

Performance benchmarking in complex real-time 3D environments often requires repetitive manual setup, configuration changes, camera traversal, and profiling data collection.

Unreal Automated Benchmark is designed to streamline this workflow by automating benchmark execution under controlled and repeatable test conditions.

The tool enables users to configure multiple benchmark scenarios, execute repeated profiling sessions, and visualize location-specific performance regressions directly within the Unreal Editor.

Performance data is exported to a separate Python-based analysis pipeline, decoupling benchmark execution from statistical analysis and reporting.

## Key Features

### Benchmark Configuration

- Configurable benchmark scenarios through a dedicated editor interface
- Scenario-specific Console Variable (CVar) configurations
- Data Layer-based scene configuration
- Baseline and candidate scenario definitions
- Configurable warm-up duration, traversal speed, and benchmark repetition count

### Automated Benchmark Execution

- Automated Play In Editor (PIE) session management
- Sequential execution of multiple benchmark scenarios
- Automatic PIE session restart between benchmark runs
- Finite State Machine (FSM) for benchmark lifecycle management
- Automated warm-up, data capture, and session termination

### Controlled Camera Traversal

- User-defined benchmark paths using spline components
- Constant-speed camera movement along benchmark paths
- Consistent spatial traversal across benchmark scenarios
- Synchronized performance metrics and spline distance data

### Performance Data Collection

- Integration with Unreal Engine's CSV Profiler
- Automated profiling capture and export
- Session-based data organization
- Unique session identifiers to preserve historical benchmark results
- Structured data export for external performance analysis

### Spatial Performance Visualization

- In-editor visualization of analyzed performance data
- Color-coded spline segments representing spatial performance metrics
- Absolute performance visualization for individual scenarios
- Relative performance comparison against a baseline scenario
- Location-specific identification of performance regressions

## System Architecture

```text
Editor Interface
       |
       v
Benchmark Controller (Editor Subsystem)
       |
       |-- Scenario Configuration
       |-- Run Sequencing
       |-- PIE Session Management
       |
       v
Benchmark Actor (Runtime)
       |
       |-- CVar & Data Layer Configuration
       |-- Spline-based Camera Traversal
       |-- Benchmark State Management
       |-- Performance Data Capture
       |
       v
Session-based CSV Export
       |
       v
External Performance Analyzer (Python)
       |
       v
Structured Analysis Results
       |
       v
Unreal Editor Spatial Visualization
```

## Technical Stack

| Category | Technology |
|---|---|
| Engine | Unreal Engine 5 |
| Language | C++ |
| Editor Interface | Editor Utility Widget |
| Editor Architecture | Unreal Editor Subsystem |
| Runtime Architecture | Actor-based Components |
| Execution Control | Finite State Machine |
| Camera Traversal | Spline Component |
| Profiling | Unreal CSV Profiler |
| Scene Configuration | CVars, Data Layers |
| Data Formats | CSV, JSON |
| Visualization | Spline Mesh Components, Dynamic Material Instances |

## Design Principles

- **Automation** — Eliminate repetitive manual benchmark setup and execution
- **Reproducibility** — Maintain consistent traversal paths and controlled test conditions across benchmark runs
- **Separation of Concerns** — Separate editor-side orchestration, runtime execution, and external data analysis
- **Configurability** — Support flexible benchmark scenarios without requiring code modifications
- **Data Persistence** — Preserve historical benchmark sessions for future analysis and comparison
- **Actionability** — Connect performance metrics to spatial locations within the 3D environment

## Related Project

[Python Performance Analyzer](https://github.com/JinPark77/PerformanceAnalyzer)

A companion Python-based analysis tool responsible for processing benchmark data, performing statistical analysis, detecting spatial performance regressions, and generating interactive HTML reports.
The benchmark execution and analysis systems are maintained in separate repositories.
