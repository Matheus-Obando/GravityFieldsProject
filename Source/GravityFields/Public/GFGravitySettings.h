#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GFGravitySettings.generated.h"

/** Settings of the Gravity Fields plugin for the whole project, under Project Settings > Plugins > Gravity Fields. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Gravity Fields"))
class GRAVITYFIELDS_API UGFGravitySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	//~ Begin UDeveloperSettings Interface
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
	//~ End UDeveloperSettings Interface

	/**
	 * What characters, projectiles and physics objects do after leaving every gravity field: when on, they keep the last
	 * field's gravity; when off, they go back to the level's normal gravity. Each field can choose otherwise in its
	 * Gravity After Leaving setting.
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Gravity Fields")
	bool bKeepLastGravityOutsideFields = false;
};
