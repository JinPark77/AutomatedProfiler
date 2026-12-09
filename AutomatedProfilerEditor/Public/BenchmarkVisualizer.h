// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Runtime/Engine/Classes/GameFramework/Actor.h"
#include "BenchmarkVisualizer.generated.h"

UCLASS()
class AUTOMATEDPROFILEREDITOR_API ABenchmarkVisualizer : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ABenchmarkVisualizer();
	TObjectPtr<UInstancedStaticMeshComponent> SegmentISM;

	UStaticMesh* SegmentMesh = nullptr;
	UMaterial* SegmentMaterial = nullptr;

	void AddSegments(const FTransform& Transform, const FLinearColor& Color);
	void ClearSegments();
	
private:
	void InitializeVisualizer();
	void SetInstanceColor(int32 InstanceIndex, const FLinearColor& Color);


};
