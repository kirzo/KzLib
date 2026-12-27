// Copyright 2026 kirzo

#include "KzGraphEditingLibrary.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "GraphEditor.h"
#include "KzEdGraph.h"
#include "KzEdGraphNode.h"
#include "KzEdGraphSchema.h"
#include "KzGraph.h"
#include "KzGraphEditorUtils.h"
#include "ScopedTransaction.h"
#include "UObject/Stack.h"

#define LOCTEXT_NAMESPACE "KzGraphEditingLibrary"

namespace
{
	/** Refuses the edit: the Python call or tool call that asked for it raises Why as its error. */
	bool Refuse(const FString& Why)
	{
		FFrame::KismetExecutionMessage(*Why, ELogVerbosity::Error);
		return false;
	}

	/** The asset's editor graph, made as opening the asset would when it has none. */
	UKzEdGraph* GetEdGraph(UKzGraph* Graph)
	{
		if (!Graph)
		{
			Refuse(TEXT("No graph given."));
			return nullptr;
		}

		if (!Graph->EdGraph)
		{
			UKzEdGraph::CreateFor(*Graph);
		}
		return Cast<UKzEdGraph>(Graph->EdGraph);
	}

	UEdGraphPin* FindPin(UKzEdGraphNodeBase* Node, FName Name, EEdGraphPinDirection Direction)
	{
		if (!Node)
		{
			Refuse(TEXT("No node given."));
			return nullptr;
		}

		UEdGraphPin* Pin = Node->FindPin(Name, Direction);
		if (!Pin)
		{
			Refuse(FString::Printf(TEXT("%s has no %s named %s."), *Node->GetNodeTitle(ENodeTitleType::ListView).ToString(), Direction == EGPD_Output ? TEXT("output") : TEXT("input"), *Name.ToString()));
		}
		return Pin;
	}
}

TArray<UKzEdGraphNodeBase*> UKzGraphEditingLibrary::GetNodes(UKzGraph* Graph)
{
	TArray<UKzEdGraphNodeBase*> Nodes;
	if (const UKzEdGraph* EdGraph = GetEdGraph(Graph))
	{
		for (UEdGraphNode* Node : EdGraph->Nodes)
		{
			if (UKzEdGraphNodeBase* KzNode = Cast<UKzEdGraphNodeBase>(Node))
			{
				Nodes.Add(KzNode);
			}
		}
	}
	return Nodes;
}

UKzEdGraphNode* UKzGraphEditingLibrary::FindEntryNode(UKzGraph* Graph, FName Entry)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}

	// As opening the asset does.
	if (EdGraph->SyncRequiredEntries())
	{
		EdGraph->Compile();
	}

	for (UKzEdGraphNodeBase* Each : GetNodes(Graph))
	{
		UKzEdGraphNode* Node = Cast<UKzEdGraphNode>(Each);
		if (Node && Node->Node.IsValid() && Node->Node.Get().GetEntryName() == Entry)
		{
			return Node;
		}
	}

	Refuse(FString::Printf(TEXT("%s has no entry named %s."), *Graph->GetName(), *Entry.ToString()));
	return nullptr;
}

TArray<FName> UKzGraphEditingLibrary::GetPinNames(UKzEdGraphNodeBase* Node, bool bOutputs)
{
	TArray<FName> Names;
	if (!Node)
	{
		Refuse(TEXT("No node given."));
		return Names;
	}

	for (const UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin->Direction == (bOutputs ? EGPD_Output : EGPD_Input))
		{
			Names.Add(Pin->PinName);
		}
	}
	return Names;
}

TArray<UKzEdGraphNode*> UKzGraphEditingLibrary::GetLinkedNodes(UKzEdGraphNodeBase* Node, FName Output)
{
	TArray<UKzEdGraphNode*> Nodes;
	const UEdGraphPin* Pin = FindPin(Node, Output, EGPD_Output);
	const UKzGraph* Asset = Pin ? KzGraphEditor::GetGraphAsset(Node->GetGraph()) : nullptr;
	if (!Asset)
	{
		return Nodes;
	}

	TArray<UEdGraphPin*> Targets;
	KzGraphEditor::GatherTargets(*Pin, Asset->GetFlow(), Targets);
	for (const UEdGraphPin* Target : Targets)
	{
		if (UKzEdGraphNode* Linked = Cast<UKzEdGraphNode>(Target->GetOwningNode()))
		{
			Nodes.AddUnique(Linked);
		}
	}
	return Nodes;
}

UKzEdGraphNode* UKzGraphEditingLibrary::AddNode(UKzGraph* Graph, UScriptStruct* NodeStruct, FVector2D Position)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}

	bool bTaken = false;
	UKzEdGraphSchema::ForEachNodeStruct(*Graph, [NodeStruct, &bTaken](const UScriptStruct* Struct) { bTaken |= Struct == NodeStruct; });
	if (!bTaken)
	{
		Refuse(FString::Printf(TEXT("%s takes no %s nodes."), *Graph->GetName(), NodeStruct ? *NodeStruct->GetName() : TEXT("null")));
		return nullptr;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddNode", "Add Node"));
	EdGraph->Modify();
	UKzEdGraphNode* Node = UKzEdGraphSchema::CreateNode(*EdGraph, NodeStruct, FVector2f(Position), false);
	EdGraph->NotifyGraphChanged();
	return Node;
}

UKzEdGraphNode* UKzGraphEditingLibrary::AddNodeForAsset(UKzGraph* Graph, UObject* Asset, FVector2D Position)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}

	TInstancedStruct<FKzGraphNode> Made;
	if (!Asset || !Graph->MakeNodeForAsset(*Asset, Made) || !Made.IsValid())
	{
		Refuse(FString::Printf(TEXT("%s makes no node from %s."), *Graph->GetName(), *GetNameSafe(Asset)));
		return nullptr;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddNodeForAsset", "Add Node From Asset"));
	EdGraph->Modify();
	UKzEdGraphNode* Node = UKzEdGraphSchema::CreateNode(*EdGraph, Made, FVector2f(Position), false);
	EdGraph->NotifyGraphChanged();
	return Node;
}

UKzEdGraphNode_Reroute* UKzGraphEditingLibrary::AddReroute(UKzGraph* Graph, FVector2D Position)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	return EdGraph ? Cast<UKzEdGraphNode_Reroute>(FKzGraphSchemaAction_Reroute().PerformAction(EdGraph, nullptr, FVector2f(Position), false)) : nullptr;
}

UKzEdGraphNode_Label* UKzGraphEditingLibrary::AddLabel(UKzGraph* Graph, FName Name, FVector2D Position)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}
	if (Name.IsNone() || !UKzEdGraphNode_Label::FindAll(*EdGraph, Name).IsEmpty() || UKzEdGraphNode_GoTo::FindTarget(*EdGraph, Name))
	{
		Refuse(FString::Printf(TEXT("%s needs a Label name of its own: %s is empty or taken."), *Graph->GetName(), *Name.ToString()));
		return nullptr;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddLabel", "Add Label"));
	FKzGraphSchemaAction_GoTo Action;
	Action.bLabel = true;
	UKzEdGraphNode_Label* Label = CastChecked<UKzEdGraphNode_Label>(Action.PerformAction(EdGraph, nullptr, FVector2f(Position), false));
	Label->OnRenameNode(Name.ToString());
	return Label;
}

UKzEdGraphNode_GoTo* UKzGraphEditingLibrary::AddGoTo(UKzGraph* Graph, FName Target, FVector2D Position)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return nullptr;
	}
	if (!UKzEdGraphNode_GoTo::FindTarget(*EdGraph, Target))
	{
		Refuse(FString::Printf(TEXT("%s has no Label or Entry named %s."), *Graph->GetName(), *Target.ToString()));
		return nullptr;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddGoTo", "Add Go To"));
	UKzEdGraphNode_GoTo* GoTo = CastChecked<UKzEdGraphNode_GoTo>(FKzGraphSchemaAction_GoTo().PerformAction(EdGraph, nullptr, FVector2f(Position), false));
	GoTo->Target = Target;
	GoTo->PostEditChange();
	return GoTo;
}

bool UKzGraphEditingLibrary::StraightenConnections(UKzGraph* Graph, const TArray<UKzEdGraphNodeBase*>& Nodes)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return false;
	}

	// Where a pin sits in its node is only known once drawn.
	const TSharedPtr<SGraphEditor> Editor = SGraphEditor::FindGraphEditorForGraph(EdGraph);
	if (!Editor.IsValid())
	{
		return Refuse(FString::Printf(TEXT("Open %s in its editor first."), *Graph->GetName()));
	}

	Editor->ClearSelectionSet();
	for (UKzEdGraphNodeBase* Node : Nodes)
	{
		if (Node && Node->GetGraph() == EdGraph)
		{
			Editor->SetNodeSelection(Node, true);
		}
	}
	KzGraphEditor::StraightenConnections(*Editor);
	return true;
}

bool UKzGraphEditingLibrary::RemoveNode(UKzEdGraphNodeBase* Node)
{
	UEdGraph* EdGraph = Node ? Node->GetGraph() : nullptr;
	if (!EdGraph)
	{
		return Refuse(TEXT("No node given."));
	}
	if (!Node->CanUserDeleteNode())
	{
		return Refuse(FString::Printf(TEXT("%s can't be removed."), *Node->GetNodeTitle(ENodeTitleType::ListView).ToString()));
	}

	const FScopedTransaction Transaction(LOCTEXT("RemoveNode", "Remove Node"));
	EdGraph->Modify();
	Node->Modify();
	Node->DestroyNode();
	return true;
}

bool UKzGraphEditingLibrary::Link(UKzEdGraphNodeBase* From, FName Output, UKzEdGraphNodeBase* To, FName Input)
{
	// One refusal at a time: the first is the one the caller reads.
	UEdGraphPin* OutputPin = FindPin(From, Output, EGPD_Output);
	UEdGraphPin* InputPin = OutputPin ? FindPin(To, Input, EGPD_Input) : nullptr;
	if (!InputPin)
	{
		return false;
	}
	if (From->GetGraph() != To->GetGraph())
	{
		return Refuse(FString::Printf(TEXT("%s and %s are in different graphs."), *From->GetNodeTitle(ENodeTitleType::ListView).ToString(), *To->GetNodeTitle(ENodeTitleType::ListView).ToString()));
	}

	const UEdGraphSchema* Schema = From->GetSchema();
	const FPinConnectionResponse Response = Schema->CanCreateConnection(OutputPin, InputPin);
	if (Response.Response == CONNECT_RESPONSE_DISALLOW)
	{
		return Refuse(FString::Printf(TEXT("Can't link %s to %s: %s"), *From->GetNodeTitle(ENodeTitleType::ListView).ToString(), *To->GetNodeTitle(ENodeTitleType::ListView).ToString(), *Response.Message.ToString()));
	}

	const FScopedTransaction Transaction(LOCTEXT("Link", "Link Pins"));
	return Schema->TryCreateConnection(OutputPin, InputPin);
}

bool UKzGraphEditingLibrary::Unlink(UKzEdGraphNodeBase* From, FName Output, UKzEdGraphNodeBase* To, FName Input)
{
	UEdGraphPin* OutputPin = FindPin(From, Output, EGPD_Output);
	UEdGraphPin* InputPin = OutputPin ? FindPin(To, Input, EGPD_Input) : nullptr;
	if (!InputPin)
	{
		return false;
	}
	if (!OutputPin->LinkedTo.Contains(InputPin))
	{
		return Refuse(FString::Printf(TEXT("%s isn't linked to %s."), *From->GetNodeTitle(ENodeTitleType::ListView).ToString(), *To->GetNodeTitle(ENodeTitleType::ListView).ToString()));
	}

	const FScopedTransaction Transaction(LOCTEXT("Unlink", "Break Link"));
	From->GetSchema()->BreakSinglePinLink(OutputPin, InputPin);
	return true;
}

TArray<FKzValidationIssue> UKzGraphEditingLibrary::Compile(UKzGraph* Graph)
{
	UKzEdGraph* EdGraph = GetEdGraph(Graph);
	if (!EdGraph)
	{
		return {};
	}

	EdGraph->Compile();
	return EdGraph->GetCompileIssues();
}

#undef LOCTEXT_NAMESPACE