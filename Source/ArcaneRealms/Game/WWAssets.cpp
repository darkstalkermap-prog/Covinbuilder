// Arcane Realms: The Worldweaver
#include "Game/WWAssets.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace
{
	UStaticMesh* LoadShape(const TCHAR* Path)
	{
		return LoadObject<UStaticMesh>(nullptr, Path);
	}

	UMaterialInterface* LoadFallbackMaterial()
	{
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}

	UMaterialInterface* LoadProjectMaterial(const TCHAR* Name)
	{
		const FString Package = FString::Printf(TEXT("/Game/ArcaneRealms/Materials/%s"), Name);
		if (FPackageName::DoesPackageExist(Package))
		{
			if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name)))
			{
				return Mat;
			}
		}
		return LoadFallbackMaterial();
	}
}

namespace WWAssets
{
	UStaticMesh* Cube()     { return LoadShape(TEXT("/Engine/BasicShapes/Cube.Cube")); }
	UStaticMesh* Sphere()   { return LoadShape(TEXT("/Engine/BasicShapes/Sphere.Sphere")); }
	UStaticMesh* Cylinder() { return LoadShape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); }
	UStaticMesh* Cone()     { return LoadShape(TEXT("/Engine/BasicShapes/Cone.Cone")); }
	UStaticMesh* Plane()    { return LoadShape(TEXT("/Engine/BasicShapes/Plane.Plane")); }

	bool HasProjectMaterials()
	{
		return FPackageName::DoesPackageExist(TEXT("/Game/ArcaneRealms/Materials/M_WW_Terrain"));
	}

	UMaterialInterface* TintMaterial()    { return LoadProjectMaterial(TEXT("M_WW_Tint")); }
	UMaterialInterface* TerrainMaterial() { return LoadProjectMaterial(TEXT("M_WW_Terrain")); }
	UMaterialInterface* WaterMaterial()   { return LoadProjectMaterial(TEXT("M_WW_Water")); }
	UMaterialInterface* GlowMaterial()    { return LoadProjectMaterial(TEXT("M_WW_Glow")); }

	UMaterialInstanceDynamic* MakeTint(UObject* Outer, const FLinearColor& Color, float Roughness, float Emissive)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(TintMaterial(), Outer);
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			Mid->SetScalarParameterValue(TEXT("Roughness"), Roughness);
			Mid->SetScalarParameterValue(TEXT("Emissive"), Emissive);
		}
		return Mid;
	}

	UMaterialInstanceDynamic* MakeGlow(UObject* Outer, const FLinearColor& Color, float Opacity, float Emissive)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(GlowMaterial(), Outer);
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			Mid->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			Mid->SetScalarParameterValue(TEXT("Emissive"), Emissive);
		}
		return Mid;
	}
}
