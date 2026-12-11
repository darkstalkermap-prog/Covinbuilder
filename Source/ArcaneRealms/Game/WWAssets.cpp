// Arcane Realms: The Worldweaver
#include "Game/WWAssets.h"
#include "Misc/CommandLine.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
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
	UMaterialInterface* WaterMaterial()
	{
		// Single Layer Water (built by ww_import_assets.build_water_material), else the simple one.
		const TCHAR* Package = TEXT("/Game/ArcaneRealms/Materials/M_WW_WaterSLW");
		if (!FParse::Param(FCommandLine::Get(), TEXT("WWSimpleWater")) && FPackageName::DoesPackageExist(Package))
		{
			if (UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArcaneRealms/Materials/M_WW_WaterSLW.M_WW_WaterSLW")))
			{
				return Water;
			}
		}
		return LoadProjectMaterial(TEXT("M_WW_Water"));
	}
	UMaterialInterface* GlowMaterial()    { return LoadProjectMaterial(TEXT("M_WW_Glow")); }

	UMaterialInterface* TerrainPBRMaterial()
	{
		const TCHAR* Package = TEXT("/Game/ArcaneRealms/Materials/M_WW_TerrainPBR");
		return FPackageName::DoesPackageExist(Package)
			? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArcaneRealms/Materials/M_WW_TerrainPBR.M_WW_TerrainPBR"))
			: nullptr;
	}

	UMaterialInterface* SurfaceMaterial(const TCHAR* Slot)
	{
		if (!Slot || !*Slot)
		{
			return nullptr;
		}
		const FString Package = FString::Printf(TEXT("/Game/ArcaneRealms/Materials/Surfaces/MI_WW_%s"), Slot);
		return FPackageName::DoesPackageExist(Package)
			? LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.MI_WW_%s"), *Package, Slot))
			: nullptr;
	}

	UMaterialInstanceDynamic* MakeSurface(UObject* Outer, const TCHAR* Slot, const FLinearColor& Tint)
	{
		UMaterialInterface* Parent = SurfaceMaterial(Slot);
		UMaterialInstanceDynamic* Mid = Parent ? UMaterialInstanceDynamic::Create(Parent, Outer) : nullptr;
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Tint"), Tint);
		}
		return Mid;
	}

	void FindNatureMeshes(const TCHAR* Slot, TArray<UStaticMesh*>& OutMeshes)
	{
		OutMeshes.Reset();
		const FString Path = FString::Printf(TEXT("/Game/ArcaneRealms/Nature/%s"), Slot);
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		Registry.ScanPathsSynchronous({ Path }, false);

		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(*Path), Assets, true);
		Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.GetObjectPathString() < B.GetObjectPathString(); });
		for (const FAssetData& Asset : Assets)
		{
			if (UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset()))
			{
				OutMeshes.Add(Mesh);
			}
		}
	}

	UObject* LoadFirstExisting(UClass* Class, std::initializer_list<const TCHAR*> ObjectPaths)
	{
		for (const TCHAR* ObjectPath : ObjectPaths)
		{
			const FString Package = FPackageName::ObjectPathToPackageName(FString(ObjectPath));
			if (FPackageName::DoesPackageExist(Package))
			{
				if (UObject* Object = StaticLoadObject(Class, nullptr, ObjectPath))
				{
					return Object;
				}
			}
		}
		return nullptr;
	}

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

	UMaterialInstanceDynamic* MakeFalls(UObject* Outer, const FLinearColor& Color, float Opacity, float Speed, const FVector2D& Tiling, float Emissive)
	{
		if (!FPackageName::DoesPackageExist(TEXT("/Game/ArcaneRealms/Materials/M_WW_Falls")))
		{
			return MakeGlow(Outer, Color, Opacity * 0.8f, 0.6f);
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(LoadProjectMaterial(TEXT("M_WW_Falls")), Outer);
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			Mid->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			Mid->SetScalarParameterValue(TEXT("Speed"), Speed);
			Mid->SetVectorParameterValue(TEXT("Tiling"), FLinearColor(Tiling.X, Tiling.Y, 0.f, 0.f));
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
