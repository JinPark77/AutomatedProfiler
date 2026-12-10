// Copyright (c) 2026 Jin Park. All rights reserved.


#include "BenchmarkVisualizer.h"
#include "Runtime/Engine/Classes/Components/InstancedStaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"


ABenchmarkVisualizer::ABenchmarkVisualizer()
{
	PrimaryActorTick.bCanEverTick = false;
	
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MeshAsset(TEXT("/Game/AutomatedBenchmark/SM_ProfileCylinder"));
	if (MeshAsset.Succeeded())
	{
		SegmentMesh = MeshAsset.Object;
	}
	static ConstructorHelpers::FObjectFinder<UMaterial> MaterialAsset(TEXT("/Game/AutomatedBenchmark/M_SegmentVisualization"));
	if (MaterialAsset.Succeeded())
	{
		SegmentMaterial = MaterialAsset.Object;
	}
	
	InitializeVisualizer();
}


void ABenchmarkVisualizer::InitializeVisualizer()
{
	SegmentISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>("SegmentISM");

	SetRootComponent(SegmentISM);

	SegmentISM->SetStaticMesh(SegmentMesh);
	SegmentISM->SetMaterial(0, SegmentMaterial);
	SegmentISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SegmentISM->SetCastShadow(false);
	SegmentISM->SetCanEverAffectNavigation(false);
	SegmentISM->NumCustomDataFloats = 3;

	SetActorHiddenInGame(true);
}

void ABenchmarkVisualizer::AddSegments(const FTransform& Transform, const FLinearColor& Color)
{
	if (!SegmentMesh)
	{
		return;
	}

	const int32 InstanceIndex = SegmentISM->AddInstance(Transform, true);
	if (InstanceIndex != INDEX_NONE)
	{
		SetInstanceColor(InstanceIndex, Color);
	}
}
void ABenchmarkVisualizer::ClearSegments()
{
	SegmentISM->ClearInstances();
	
}

void ABenchmarkVisualizer::SetInstanceColor(int32 InstanceIndex, const FLinearColor& Color)
{
	// The material reads RGB from custom data slots 0–2. Refresh rendering after the final channel.
	SegmentISM->SetCustomDataValue(InstanceIndex, 0, Color.R, false);
	SegmentISM->SetCustomDataValue(InstanceIndex, 1, Color.G, false);
	SegmentISM->SetCustomDataValue(InstanceIndex, 2, Color.B, true);
}


