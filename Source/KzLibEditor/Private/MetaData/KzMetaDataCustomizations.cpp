// Copyright 2026 kirzo

#include "MetaData/KzMetaDataCustomizations.h"
#include "BlueprintEditorModule.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/UserDefinedStruct.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IDetailGroup.h"
#include "IDetailsView.h"
#include "IPropertyUtilities.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Composite.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_Tunnel.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/StructureEditorUtils.h"
#include "MetaData/KzBlueprintMetaData.h"
#include "MetaData/KzMetaDataRows.h"
#include "MetaData/KzMetaDataTarget.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/PropertyWrapper.h"
#include "UserDefinedStructure/UserDefinedStructEditorData.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "KzMetaDataCustomizations"

namespace
{
	UBlueprint* GetEditedBlueprint(const TSharedPtr<IBlueprintEditor>& BlueprintEditor)
	{
		const TArray<UObject*>* Objects = BlueprintEditor.IsValid() ? BlueprintEditor->GetObjectsCurrentlyBeingEdited() : nullptr;
		return Objects && Objects->Num() == 1 ? Cast<UBlueprint>((*Objects)[0]) : nullptr;
	}

	UObject* GetSingleObject(const IDetailLayoutBuilder& DetailLayout)
	{
		TArray<TWeakObjectPtr<UObject>> Objects;
		DetailLayout.GetObjectsBeingCustomized(Objects);
		return Objects.Num() == 1 ? Objects[0].Get() : nullptr;
	}

	TFunction<void()> MakeRefresh(const IDetailLayoutBuilder& DetailLayout)
	{
		const TWeakPtr<IPropertyUtilities> WeakUtilities = DetailLayout.GetPropertyUtilities();
		return [WeakUtilities]
		{
			if (const TSharedPtr<IPropertyUtilities> Utilities = WeakUtilities.Pin())
			{
				Utilities->ForceRefresh();
			}
		};
	}

	/** The entry node the function details show, found from what is selected as the engine does: the graph, one of its nodes or a call to it. */
	UK2Node_EditablePinBase* FindEntryNode(UObject* Object)
	{
		const UEdGraph* Graph = Cast<UEdGraph>(Object);
		if (const UK2Node_Composite* Composite = Cast<UK2Node_Composite>(Object))
		{
			Graph = Composite->BoundGraph;
		}
		else if (!Object->IsA<UK2Node_MacroInstance>() && (Object->IsA<UK2Node_Tunnel>() || Object->IsA<UK2Node_FunctionTerminator>()))
		{
			Graph = CastChecked<UK2Node>(Object)->GetGraph();
		}
		else if (const UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(Object))
		{
			Graph = FindObject<UEdGraph>(Call->GetBlueprint(), *Call->FunctionReference.GetMemberName().ToString());
		}
		else if (!Graph)
		{
			return Cast<UK2Node_CustomEvent>(Object);
		}

		TWeakObjectPtr<UK2Node_EditablePinBase> Entry, Result;
		if (Graph)
		{
			FBlueprintEditorUtils::GetEntryAndResultNodes(Graph, Entry, Result);
		}
		return Entry.Get();
	}

	/** Puts Category right after After. */
	void SortAfter(IDetailLayoutBuilder& DetailLayout, FName After, FName Category)
	{
		DetailLayout.SortCategories([After, Category](const TMap<FName, IDetailCategoryBuilder*>& Categories)
		{
			IDetailCategoryBuilder* const* AfterCategory = Categories.Find(After);
			IDetailCategoryBuilder* const* MovedCategory = Categories.Find(Category);
			if (!AfterCategory || !MovedCategory)
			{
				return;
			}

			const int32 Order = (*AfterCategory)->GetSortOrder();
			for (const TPair<FName, IDetailCategoryBuilder*>& Pair : Categories)
			{
				if (Pair.Value->GetSortOrder() > Order)
				{
					Pair.Value->SetSortOrder(Pair.Value->GetSortOrder() + 1);
				}
			}
			(*MovedCategory)->SetSortOrder(Order + 1);
		});
	}

	IDetailCategoryBuilder& EditMetaDataCategory(IDetailLayoutBuilder& DetailLayout, FName After)
	{
		SortAfter(DetailLayout, After, TEXT("Metadata"));
		return DetailLayout.EditCategory(TEXT("Metadata"), LOCTEXT("Metadata", "Metadata"));
	}

	// Property Visibility

	constexpr EPropertyFlags VisibilityFlags = CPF_EditConst | CPF_DisableEditOnInstance | CPF_DisableEditOnTemplate;
	constexpr EPropertyFlags HiddenFlags = CPF_DisableEditOnInstance | CPF_DisableEditOnTemplate;

	struct FVisibilityOption
	{
		EPropertyFlags Flags;
		FText Name;
		FText ToolTip;
	};

	const TArray<FVisibilityOption>& GetVisibilityOptions()
	{
		static const TArray<FVisibilityOption> Options = {
			{ CPF_None, LOCTEXT("EditAnywhere", "Edit Anywhere"), LOCTEXT("EditAnywhereTooltip", "Editable on the class defaults and on instances.") },
			{ CPF_DisableEditOnInstance, LOCTEXT("EditDefaultsOnly", "Edit Defaults Only"), LOCTEXT("EditDefaultsOnlyTooltip", "Editable on the class defaults, hidden on instances.") },
			{ CPF_DisableEditOnTemplate, LOCTEXT("EditInstanceOnly", "Edit Instance Only"), LOCTEXT("EditInstanceOnlyTooltip", "Editable on instances, hidden on the class defaults.") },
			{ CPF_EditConst, LOCTEXT("VisibleAnywhere", "Visible Anywhere"), LOCTEXT("VisibleAnywhereTooltip", "Read only on the class defaults and on instances.") },
			{ CPF_EditConst | CPF_DisableEditOnInstance, LOCTEXT("VisibleDefaultsOnly", "Visible Defaults Only"), LOCTEXT("VisibleDefaultsOnlyTooltip", "Read only on the class defaults, hidden on instances.") },
			{ CPF_EditConst | CPF_DisableEditOnTemplate, LOCTEXT("VisibleInstanceOnly", "Visible Instance Only"), LOCTEXT("VisibleInstanceOnlyTooltip", "Read only on instances, hidden on the class defaults.") },
			{ HiddenFlags, LOCTEXT("Hidden", "Hidden"), LOCTEXT("HiddenTooltip", "Hidden on the class defaults and on instances.") }
		};
		return Options;
	}

	const FVisibilityOption& FindVisibilityOption(EPropertyFlags Flags)
	{
		// Hidden everywhere, read only or not
		if (EnumHasAllFlags(Flags, HiddenFlags))
		{
			Flags = HiddenFlags;
		}

		const TArray<FVisibilityOption>& Options = GetVisibilityOptions();
		const FVisibilityOption* Option = Options.FindByPredicate([Flags](const FVisibilityOption& Candidate)
		{
			return Candidate.Flags == Flags;
		});
		return Option ? *Option : Options[0];
	}

	EPropertyFlags GetVisibility(const UBlueprint* Blueprint, FName VarName)
	{
		const int32 Index = Blueprint ? FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VarName) : INDEX_NONE;
		return Index != INDEX_NONE ? EPropertyFlags(Blueprint->NewVariables[Index].PropertyFlags & VisibilityFlags) : CPF_None;
	}

	void SetVisibility(UBlueprint* Blueprint, FName VarName, EPropertyFlags Flags)
	{
		const int32 Index = Blueprint ? FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VarName) : INDEX_NONE;
		if (Index == INDEX_NONE || GetVisibility(Blueprint, VarName) == Flags)
		{
			return;
		}

		const FScopedTransaction Transaction(LOCTEXT("SetPropertyVisibility", "Set Property Visibility"));
		Blueprint->Modify();
		uint64& PropertyFlags = Blueprint->NewVariables[Index].PropertyFlags;
		PropertyFlags = (PropertyFlags & ~uint64(VisibilityFlags)) | uint64(Flags);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	}

	/** A dropdown with the seven states, and a checkbox per flag. */
	void AddPropertyVisibility(IDetailCategoryBuilder& Category, UBlueprint* Blueprint, FName VarName)
	{
		const TWeakObjectPtr<UBlueprint> WeakBlueprint = Blueprint;
		auto Get = [WeakBlueprint, VarName]
		{
			return GetVisibility(WeakBlueprint.Get(), VarName);
		};
		auto Set = [WeakBlueprint, VarName](EPropertyFlags Flags)
		{
			SetVisibility(WeakBlueprint.Get(), VarName, Flags);
		};

		const FText Label = LOCTEXT("PropertyVisibility", "Property Visibility");
		IDetailGroup& Group = Category.AddGroup(TEXT("PropertyVisibility"), Label);
		Group.HeaderRow()
		.NameContent()
		[
			SNew(STextBlock)
			.Text(Label)
			.ToolTipText(LOCTEXT("PropertyVisibilityTooltip", "Where the variable shows in details panels, and whether it can be edited there."))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		[
			SNew(SComboButton)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text_Lambda([Get] { return FindVisibilityOption(Get()).Name; })
				.ToolTipText_Lambda([Get] { return FindVisibilityOption(Get()).ToolTip; })
				.Font(IDetailLayoutBuilder::GetDetailFont())
			]
			.OnGetMenuContent_Lambda([Set]
			{
				FMenuBuilder Menu(true, nullptr);
				for (const FVisibilityOption& Option : GetVisibilityOptions())
				{
					const EPropertyFlags Flags = Option.Flags;
					Menu.AddMenuEntry(Option.Name, Option.ToolTip, FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([Set, Flags] { Set(Flags); })));
				}
				return Menu.MakeWidget();
			})
		];

		auto AddFlagRow = [&Group, Get, Set](const FText& Name, const FText& ToolTip, EPropertyFlags Flag)
		{
			Group.AddWidgetRow()
			.FilterString(Name)
			.NameContent()
			[
				SNew(STextBlock)
				.Text(Name)
				.ToolTipText(ToolTip)
				.Font(IDetailLayoutBuilder::GetDetailFont())
			]
			.ValueContent()
			[
				SNew(SCheckBox)
				.ToolTipText(ToolTip)
				.IsChecked_Lambda([Get, Flag]
				{
					return EnumHasAnyFlags(Get(), Flag) ? ECheckBoxState::Unchecked : ECheckBoxState::Checked;
				})
				.OnCheckStateChanged_Lambda([Get, Set, Flag](ECheckBoxState State)
				{
					Set(State == ECheckBoxState::Checked ? Get() & ~Flag : Get() | Flag);
				})
			];
		};

		AddFlagRow(LOCTEXT("VisibleOnDefaults", "Visible on Defaults"), LOCTEXT("VisibleOnDefaultsTooltip", "Shows on the class defaults."), CPF_DisableEditOnTemplate);
		AddFlagRow(LOCTEXT("VisibleOnInstances", "Visible on Instances"), LOCTEXT("VisibleOnInstancesTooltip", "Shows on instances. The same as Instance Editable."), CPF_DisableEditOnInstance);
		AddFlagRow(LOCTEXT("Editable", "Editable"), LOCTEXT("EditableTooltip", "Can be edited where it shows; read only if not."), CPF_EditConst);
	}

	// Struct tab

	const FName StructEditorName(TEXT("UserDefinedStructureEditor"));
	const FName StructMembersTabId(TEXT("UserDefinedStruct_MemberVariablesEditor"));
	const FName MetaDataTabId(TEXT("KzMetaData"));

	class FKzStructMetaDataCustomization : public IDetailCustomization
	{
	public:
		virtual void CustomizeDetails(IDetailLayoutBuilder& DetailLayout) override
		{
			UUserDefinedStruct* Struct = Cast<UUserDefinedStruct>(GetSingleObject(DetailLayout));
			if (!Struct)
			{
				return;
			}

			const TFunction<void()> Refresh = MakeRefresh(DetailLayout);

			IDetailCategoryBuilder& StructCategory = DetailLayout.EditCategory(TEXT("Struct"), LOCTEXT("Struct", "Struct"));
			FKzMetaDataRows::Build(MakeShared<FKzMetaDataTarget>(FKzMetaDataTarget::ForStruct(Struct)), EKzMetaDataUsage::Structs, nullptr, nullptr, StructCategory, Refresh);

			IDetailCategoryBuilder& MembersCategory = DetailLayout.EditCategory(TEXT("Members"), LOCTEXT("Members", "Members"));
			for (const FStructVariableDescription& Variable : FStructureEditorUtils::GetVarDesc(Struct))
			{
				const FProperty* Property = FStructureEditorUtils::GetPropertyByGuid(Struct, Variable.VarGuid);
				if (!Property || !FKzMetaDataRows::HasRows(EKzMetaDataUsage::StructMembers, Property, nullptr))
				{
					continue;
				}

				IDetailGroup& Group = MembersCategory.AddGroup(Variable.VarName, FText::FromString(Variable.FriendlyName), false, true);
				FKzMetaDataRows::Build(MakeShared<FKzMetaDataTarget>(FKzMetaDataTarget::ForStructMember(Struct, Variable.VarGuid)), EKzMetaDataUsage::StructMembers, Property, nullptr, Group, Refresh);
			}
		}
	};

	class SKzStructMetaData : public SCompoundWidget, public FStructureEditorUtils::INotifyOnStructChanged
	{
	public:
		SLATE_BEGIN_ARGS(SKzStructMetaData) {}
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, UUserDefinedStruct* InStruct)
		{
			Struct = InStruct;

			FDetailsViewArgs Args;
			Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
			Args.bHideSelectionTip = true;
			Args.bShowOptions = false;
			Args.bShowPropertyMatrixButton = false;

			DetailsView = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(Args);
			DetailsView->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent&) { return false; }));
			DetailsView->RegisterInstancedCustomPropertyLayout(UUserDefinedStruct::StaticClass(), FOnGetDetailCustomizationInstance::CreateLambda([]() -> TSharedRef<IDetailCustomization>
			{
				return MakeShared<FKzStructMetaDataCustomization>();
			}));
			DetailsView->SetObject(InStruct);

			ChildSlot
			[
				DetailsView.ToSharedRef()
			];
		}

		virtual void PreChange(const UUserDefinedStruct* Changed, FStructureEditorUtils::EStructureEditorChangeInfo ChangedType) override {}

		virtual void PostChange(const UUserDefinedStruct* Changed, FStructureEditorUtils::EStructureEditorChangeInfo ChangedType) override
		{
			// Members added, removed, renamed or retyped
			if (Changed == Struct.Get())
			{
				DetailsView->ForceRefresh();
			}
		}

	private:
		TWeakObjectPtr<UUserDefinedStruct> Struct;
		TSharedPtr<IDetailsView> DetailsView;
	};

	void OnAssetOpened(UObject* Asset, IAssetEditorInstance* Editor)
	{
		UUserDefinedStruct* Struct = Cast<UUserDefinedStruct>(Asset);
		if (!Struct || !Editor || Editor->GetEditorName() != StructEditorName || !UKzMetaDataSettings::Get()->bStructs)
		{
			return;
		}

		const TSharedPtr<FTabManager> TabManager = Editor->GetAssociatedTabManager();
		const TSharedPtr<SDockTab> MembersTab = TabManager ? TabManager->FindExistingLiveTab(FTabId(StructMembersTabId)) : nullptr;
		if (!MembersTab || TabManager->FindExistingLiveTab(FTabId(MetaDataTabId)))
		{
			return;
		}

		// A document tab: layouts don't keep those, so it comes back next to Structure every time the struct opens
		TabManager->InsertNewDocumentTab(MetaDataTabId, FTabManager::FLiveTabSearch(StructMembersTabId),
			SNew(SDockTab)
			.Label(LOCTEXT("MetadataTab", "Metadata"))
			[
				SNew(SKzStructMetaData, Struct)
			]);
		MembersTab->ActivateInParent(ETabActivationCause::SetDirectly);
	}

	FDelegateHandle VariableHandle;
	TArray<TPair<TSubclassOf<UK2Node_EditablePinBase>, FDelegateHandle>> FunctionHandles;
	FDelegateHandle AssetOpenedHandle;
}

TSharedPtr<IDetailCustomization> FKzVariableMetaDataCustomization::MakeInstance(TSharedPtr<IBlueprintEditor> BlueprintEditor)
{
	UBlueprint* Blueprint = GetEditedBlueprint(BlueprintEditor);
	if (!Blueprint)
	{
		return nullptr;
	}

	const TSharedRef<FKzVariableMetaDataCustomization> Customization = MakeShared<FKzVariableMetaDataCustomization>();
	Customization->Blueprint = Blueprint;
	return Customization;
}

void FKzVariableMetaDataCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{
	const UPropertyWrapper* Wrapper = Cast<UPropertyWrapper>(GetSingleObject(DetailLayout));
	const FProperty* Property = Wrapper ? Wrapper->GetProperty() : nullptr;
	UBlueprint* BlueprintObj = Blueprint.Get();
	if (!Property || !BlueprintObj)
	{
		return;
	}

	const UKzMetaDataSettings* Settings = UKzMetaDataSettings::Get();
	const UFunction* Scope = Property->GetOwner<UFunction>();
	if (Scope ? !Settings->bLocalVariables : !Settings->bVariables)
	{
		return;
	}

	// Inherited variables, components and timelines are edited where they are declared
	const FName VarName = Property->GetFName();
	UEdGraph* ScopeGraph = Scope ? FBlueprintEditorUtils::FindScopeGraph(BlueprintObj, Scope) : nullptr;
	const bool bDeclaredHere = Scope
		? ScopeGraph && FBlueprintEditorUtils::FindLocalVariable(BlueprintObj, ScopeGraph, VarName) != nullptr
		: FBlueprintEditorUtils::FindNewVariableIndex(BlueprintObj, VarName) != INDEX_NONE;

	IDetailCategoryBuilder& Category = EditMetaDataCategory(DetailLayout, TEXT("Variable"));
	if (!Scope && bDeclaredHere && Settings->bPropertyVisibility)
	{
		AddPropertyVisibility(Category, BlueprintObj, VarName);
	}

	const FKzMetaDataTarget Target = bDeclaredHere ? FKzMetaDataTarget::ForVariable(BlueprintObj, VarName, ScopeGraph) : FKzMetaDataTarget::ForValues(Property->GetMetaDataMap());
	const EKzMetaDataUsage Usage = Scope ? EKzMetaDataUsage::LocalVariables : EKzMetaDataUsage::Variables;
	FKzMetaDataRows::Build(MakeShared<FKzMetaDataTarget>(Target), Usage, Property, BlueprintObj, Category, MakeRefresh(DetailLayout));
}

TSharedPtr<IDetailCustomization> FKzFunctionMetaDataCustomization::MakeInstance(TSharedPtr<IBlueprintEditor> BlueprintEditor)
{
	return MakeShared<FKzFunctionMetaDataCustomization>();
}

void FKzFunctionMetaDataCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{
	UObject* Selected = GetSingleObject(DetailLayout);
	UK2Node_EditablePinBase* Node = Selected ? FindEntryNode(Selected) : nullptr;
	UBlueprint* Blueprint = Node ? FBlueprintEditorUtils::FindBlueprintForNode(Node) : nullptr;
	if (!Blueprint)
	{
		return;
	}

	const bool bEvent = Node->IsA<UK2Node_CustomEvent>();
	const bool bFunction = Node->IsA<UK2Node_FunctionEntry>();
	const UK2Node_Tunnel* Tunnel = ExactCast<UK2Node_Tunnel>(Node);

	// Macro instances and collapsed nodes are tunnels too: only the entry of a macro or collapsed graph
	const bool bMacro = Tunnel && Tunnel->bCanHaveOutputs;
	if (!bEvent && !bFunction && !bMacro)
	{
		return;
	}

	const UKzMetaDataSettings* Settings = UKzMetaDataSettings::Get();
	const TFunction<void()> Refresh = MakeRefresh(DetailLayout);

	if (bEvent ? Settings->bCustomEvents : bFunction ? Settings->bFunctions : Settings->bMacros)
	{
		IDetailCategoryBuilder& Category = EditMetaDataCategory(DetailLayout, TEXT("Graph"));
		FKzMetaDataRows::Build(MakeShared<FKzMetaDataTarget>(FKzMetaDataTarget::ForFunction(Node)), EKzMetaDataUsage::Functions, nullptr, Blueprint, Category, Refresh);
	}

	if (bMacro || !Settings->bParameters)
	{
		return;
	}

	// The parameters as the skeleton has them: their types decide which keys apply
	const UClass* Skeleton = Blueprint->SkeletonGeneratedClass;
	const UFunction* Function = Skeleton ? Skeleton->FindFunctionByName(UKzBlueprintMetaData::GetFunctionName(Node), EIncludeSuperFlag::ExcludeSuper) : nullptr;
	if (!Function)
	{
		return;
	}

	IDetailGroup* ParamsGroup = nullptr;
	for (const TSharedPtr<FUserPinInfo>& PinInfo : Node->UserDefinedPins)
	{
		const UEdGraphPin* Pin = PinInfo ? Node->FindPin(PinInfo->PinName, EGPD_Output) : nullptr;
		const FProperty* Property = Pin ? FindFProperty<FProperty>(Function, Pin->PinName) : nullptr;
		if (!Property || !FKzMetaDataRows::HasRows(EKzMetaDataUsage::Parameters, Property, Blueprint))
		{
			continue;
		}

		if (!ParamsGroup)
		{
			ParamsGroup = &DetailLayout.EditCategory(TEXT("Inputs")).AddGroup(TEXT("ParamMetadata"), LOCTEXT("ParamMetadata", "Param Metadata"));
		}

		const FKzMetaDataTarget Target = Node->IsEditable() ? FKzMetaDataTarget::ForParam(Blueprint, Pin->PinId) : FKzMetaDataTarget::ForValues(Property->GetMetaDataMap());
		IDetailGroup& ParamGroup = ParamsGroup->AddGroup(Pin->PinName, FText::FromName(Pin->PinName));
		FKzMetaDataRows::Build(MakeShared<FKzMetaDataTarget>(Target), EKzMetaDataUsage::Parameters, Property, Blueprint, ParamGroup, Refresh);
	}
}

void KzMetaData::Register()
{
	FBlueprintEditorModule& BlueprintEditor = FModuleManager::LoadModuleChecked<FBlueprintEditorModule>("Kismet");
	// Local variables too: the engine never asks for the local variable customizations
	VariableHandle = BlueprintEditor.RegisterVariableCustomization(FProperty::StaticClass(),
		FOnGetVariableCustomizationInstance::CreateStatic(&FKzVariableMetaDataCustomization::MakeInstance));

	for (UClass* NodeClass : { UK2Node_FunctionEntry::StaticClass(), UK2Node_CustomEvent::StaticClass(), UK2Node_Tunnel::StaticClass() })
	{
		FunctionHandles.Emplace(NodeClass, BlueprintEditor.RegisterFunctionCustomization(NodeClass,
			FOnGetFunctionCustomizationInstance::CreateStatic(&FKzFunctionMetaDataCustomization::MakeInstance)));
	}

	if (GEditor)
	{
		AssetOpenedHandle = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OnAssetOpenedInEditor().AddStatic(&OnAssetOpened);
	}
}

void KzMetaData::Unregister()
{
	if (FBlueprintEditorModule* BlueprintEditor = FModuleManager::GetModulePtr<FBlueprintEditorModule>("Kismet"))
	{
		BlueprintEditor->UnregisterVariableCustomization(FProperty::StaticClass(), VariableHandle);
		for (const TPair<TSubclassOf<UK2Node_EditablePinBase>, FDelegateHandle>& Handle : FunctionHandles)
		{
			BlueprintEditor->UnregisterFunctionCustomization(Handle.Key, Handle.Value);
		}
	}
	FunctionHandles.Reset();

	if (UAssetEditorSubsystem* AssetEditors = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr)
	{
		AssetEditors->OnAssetOpenedInEditor().Remove(AssetOpenedHandle);
	}
}

#undef LOCTEXT_NAMESPACE