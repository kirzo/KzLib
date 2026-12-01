// Copyright 2026 kirzo

#include "Kismet/KzAppLibrary.h"
#include "Misc/ConfigCacheIni.h"

FString UKzAppLibrary::GetProjectVersion()
{
	FString ProjectVersion;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), ProjectVersion, GGameIni);
	return ProjectVersion;
}

bool UKzAppLibrary::IsPackagedBuild()
{
#if WITH_EDITOR
	return false;
#else
	return true;
#endif
}