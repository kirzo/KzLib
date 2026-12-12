// Copyright 2026 kirzo

#include "Save/KzSaveParticipant.h"

namespace
{
	FSimpleMulticastDelegate ProfileChanged;

	bool OwnsScope(UObject* Object, EKzSaveScope Scope)
	{
		return Object && Object->Implements<UKzSaveParticipant>() && IKzSaveParticipant::Execute_GetSaveScope(Object) == Scope;
	}

	bool SaveProperties(UObject* Object, EKzSaveScope Scope, FKzSerializedData& OutData)
	{
		if (!OwnsScope(Object, Scope))
		{
			return false;
		}

		IKzSaveParticipant::Execute_BeforeSave(Object);
		OutData = UKzSerializationLibrary::SerializeObject(Object, EKzSerializationMode::SaveGameProperties);
		return true;
	}

	void LoadProperties(UObject* Object, EKzSaveScope Scope, FKzSerializedData& Data, int32 SaveVersion)
	{
		if (OwnsScope(Object, Scope))
		{
			UKzSerializationLibrary::DeserializeObject(Object, Data, EKzSerializationMode::SaveGameProperties);
			IKzSaveParticipant::Execute_AfterLoad(Object, SaveVersion);
		}
	}

	void ResetProperties(UObject* Object, EKzSaveScope Scope)
	{
		if (OwnsScope(Object, Scope))
		{
			IKzSaveParticipant::Execute_ResetSaveState(Object);
		}
	}
}

void IKzSaveParticipant::ResetSaveState_Implementation()
{
	UKzSerializationLibrary::ResetSaveGameProperties(Cast<UObject>(this));
}

bool IKzSaveParticipant::SaveState(EKzSaveScope Scope, FKzSerializedData& OutData)
{
	return SaveProperties(Cast<UObject>(this), Scope, OutData);
}

void IKzSaveParticipant::LoadState(EKzSaveScope Scope, FKzSerializedData& Data, int32 SaveVersion)
{
	LoadProperties(Cast<UObject>(this), Scope, Data, SaveVersion);
}

void IKzSaveParticipant::ResetState(EKzSaveScope Scope)
{
	ResetProperties(Cast<UObject>(this), Scope);
}

bool IKzSaveParticipant::SaveObject(UObject* Participant, EKzSaveScope Scope, FKzSerializedData& OutData)
{
	if (IKzSaveParticipant* Native = Cast<IKzSaveParticipant>(Participant))
	{
		return Native->SaveState(Scope, OutData);
	}
	return SaveProperties(Participant, Scope, OutData);
}

void IKzSaveParticipant::LoadObject(UObject* Participant, EKzSaveScope Scope, FKzSerializedData& Data, int32 SaveVersion)
{
	if (IKzSaveParticipant* Native = Cast<IKzSaveParticipant>(Participant))
	{
		Native->LoadState(Scope, Data, SaveVersion);
		return;
	}
	LoadProperties(Participant, Scope, Data, SaveVersion);
}

void IKzSaveParticipant::ResetObject(UObject* Participant, EKzSaveScope Scope)
{
	if (IKzSaveParticipant* Native = Cast<IKzSaveParticipant>(Participant))
	{
		Native->ResetState(Scope);
		return;
	}
	ResetProperties(Participant, Scope);
}

void IKzSaveParticipant::NotifyProfileChanged()
{
	ProfileChanged.Broadcast();
}

FSimpleMulticastDelegate& IKzSaveParticipant::OnProfileChanged()
{
	return ProfileChanged;
}