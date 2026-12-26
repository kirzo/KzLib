// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"

/**
 * Shows the Units of a FVector or FRotator property marked with ShowUnits, as in meta = (ShowUnits, Units = "Hertz").
 * The engine shows none on a vector, and always degrees on a rotator.
 */
namespace KzShowUnits
{
	void Register();
	void Unregister();
}