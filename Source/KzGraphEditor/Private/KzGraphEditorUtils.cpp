// Copyright 2026 kirzo

#include "KzGraphEditorUtils.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphNode_Comment.h"
#include "KzEdGraphNode.h"
#include "KzGraph.h"
#include "GraphEditor.h"
#include "GraphEditorActions.h"
#include "SGraphNode.h"
#include "SGraphPanel.h"
#include "SGraphPin.h"
#include "ScopedTransaction.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Moves the node of Moving sideways until Moving's center lines up with Anchor's, down a vertical flow. */
	bool AlignPins(SGraphPanel& Panel, UEdGraphPin& Anchor, UEdGraphPin& Moving)
	{
		UEdGraphNode* AnchorNode = Anchor.GetOwningNode();
		UEdGraphNode* MovingNode = Moving.GetOwningNode();
		const TSharedPtr<SGraphNode> AnchorWidget = Panel.GetNodeWidgetFromGuid(AnchorNode->NodeGuid);
		const TSharedPtr<SGraphNode> MovingWidget = Panel.GetNodeWidgetFromGuid(MovingNode->NodeGuid);
		const TSharedPtr<SGraphPin> AnchorPin = AnchorWidget.IsValid() ? AnchorWidget->FindWidgetForPin(&Anchor) : nullptr;
		const TSharedPtr<SGraphPin> MovingPin = MovingWidget.IsValid() ? MovingWidget->FindWidgetForPin(&Moving) : nullptr;
		if (!AnchorPin.IsValid() || !MovingPin.IsValid())
		{
			return false;
		}

		const float AnchorX = AnchorNode->NodePosX + AnchorPin->GetNodeOffset().X + AnchorPin->GetDesiredSize().X * 0.5f;
		const float MovingX = MovingPin->GetNodeOffset().X + MovingPin->GetDesiredSize().X * 0.5f;
		MovingNode->GetSchema()->SetNodePosition(MovingNode, FVector2f(FMath::RoundToFloat(AnchorX - MovingX), MovingNode->NodePosY));
		return true;
	}

	struct FNodeBody
	{
		FKzOnMakeGraphNodeBody Make;
		float Width = 0.0f;
	};

	TMap<TWeakObjectPtr<const UScriptStruct>, FNodeBody>& GetNodeBodies()
	{
		static TMap<TWeakObjectPtr<const UScriptStruct>, FNodeBody> NodeBodies;
		return NodeBodies;
	}

	TMap<TWeakObjectPtr<const UScriptStruct>, FKzOnGraphNodeDoubleClicked>& GetNodeDoubleClicks()
	{
		static TMap<TWeakObjectPtr<const UScriptStruct>, FKzOnGraphNodeDoubleClicked> NodeDoubleClicks;
		return NodeDoubleClicks;
	}

	/** The entry of the node's struct or its closest parent. */
	template <typename ValueType>
	const ValueType* FindForNode(const TMap<TWeakObjectPtr<const UScriptStruct>, ValueType>& Map, const UKzEdGraphNode& Node)
	{
		for (const UStruct* Struct = Node.Node.GetScriptStruct(); Struct; Struct = Struct->GetSuperStruct())
		{
			if (const ValueType* Found = Map.Find(Cast<UScriptStruct>(Struct)))
			{
				return Found;
			}
		}
		return nullptr;
	}

	void DuplicateObjects(const FProperty* Property, void* Value, UObject& Outer, TFunctionRef<bool(const FObjectProperty&, const UObject&)> ShouldCopy)
	{
		if (const FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Property))
		{
			UObject* Object = ObjectProperty->GetObjectPropertyValue(Value);
			if (Object && ShouldCopy(*ObjectProperty, *Object))
			{
				ObjectProperty->SetObjectPropertyValue(Value, DuplicateObject(Object, &Outer));
			}
		}
		else if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			if (StructProperty->Struct == FInstancedStruct::StaticStruct())
			{
				FInstancedStruct& Instanced = *static_cast<FInstancedStruct*>(Value);
				if (Instanced.IsValid())
				{
					KzGraphEditor::DuplicateObjects(Instanced.GetScriptStruct(), Instanced.GetMutableMemory(), Outer, ShouldCopy);
				}
			}
			else
			{
				KzGraphEditor::DuplicateObjects(StructProperty->Struct, Value, Outer, ShouldCopy);
			}
		}
		else if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			FScriptArrayHelper Array(ArrayProperty, Value);
			for (int32 Index = 0; Index < Array.Num(); ++Index)
			{
				DuplicateObjects(ArrayProperty->Inner, Array.GetRawPtr(Index), Outer, ShouldCopy);
			}
		}
	}

	void GatherTargets(const UEdGraphPin& Output, EKzGraphFlow Flow, TArray<UEdGraphPin*>& OutTargets, TSet<const UEdGraphNode*>& Visited)
	{
		TArray<UEdGraphPin*> Linked = Output.LinkedTo;
		Linked.RemoveAll([](const UEdGraphPin* Pin) { return !Pin; });
		KzGraphEditor::SortByFlow(Linked, Flow);

		for (UEdGraphPin* Pin : Linked)
		{
			// A reroute passes the wire on; a Go To, to what its Label's or Entry's outputs link to, or nowhere without one.
			const UEdGraphNode* Node = Pin->GetOwningNode();
			const UEdGraphNode* PassOn = nullptr;
			if (Node->IsA<UKzEdGraphNode_Reroute>())
			{
				PassOn = Node;
			}
			else if (const UKzEdGraphNode_GoTo* GoTo = Cast<UKzEdGraphNode_GoTo>(Node))
			{
				PassOn = GoTo->FindTarget();
				if (!PassOn)
				{
					continue;
				}
			}
			else
			{
				OutTargets.Add(Pin);
				continue;
			}

			bool bAlreadyVisited = false;
			Visited.Add(Node, &bAlreadyVisited);
			if (bAlreadyVisited)
			{
				continue;
			}
			for (const UEdGraphPin* NextOutput : PassOn->Pins)
			{
				if (NextOutput->Direction == EGPD_Output)
				{
					GatherTargets(*NextOutput, Flow, OutTargets, Visited);
				}
			}
		}
	}
}

void KzGraphEditor::RegisterNodeBody(const UScriptStruct* Struct, FKzOnMakeGraphNodeBody MakeBody, float NodeWidth)
{
	GetNodeBodies().Add(Struct, FNodeBody{ MoveTemp(MakeBody), NodeWidth });
}

void KzGraphEditor::UnregisterNodeBody(const UScriptStruct* Struct)
{
	// Modules can shut down after UObjects, when even looking up a weak pointer asserts
	if (UObjectInitialized())
	{
		GetNodeBodies().Remove(Struct);
	}
}

TSharedPtr<SWidget> KzGraphEditor::MakeNodeBody(const UKzEdGraphNode& Node)
{
	const FNodeBody* Body = FindForNode(GetNodeBodies(), Node);
	return Body && Body->Make.IsBound() ? Body->Make.Execute(Node) : nullptr;
}

float KzGraphEditor::GetNodeWidth(const UKzEdGraphNode& Node)
{
	const FNodeBody* Body = FindForNode(GetNodeBodies(), Node);
	return Body ? Body->Width : 0.0f;
}

void KzGraphEditor::RegisterNodeDoubleClick(const UScriptStruct* Struct, FKzOnGraphNodeDoubleClicked OnDoubleClicked)
{
	GetNodeDoubleClicks().Add(Struct, MoveTemp(OnDoubleClicked));
}

void KzGraphEditor::UnregisterNodeDoubleClick(const UScriptStruct* Struct)
{
	if (UObjectInitialized())
	{
		GetNodeDoubleClicks().Remove(Struct);
	}
}

void KzGraphEditor::DoubleClickNode(const UKzEdGraphNode& Node)
{
	if (const FKzOnGraphNodeDoubleClicked* OnDoubleClicked = FindForNode(GetNodeDoubleClicks(), Node))
	{
		OnDoubleClicked->ExecuteIfBound(Node);
	}
}

void KzGraphEditor::DuplicateObjects(const UStruct* Struct, void* Memory, UObject& Outer, TFunctionRef<bool(const FObjectProperty&, const UObject&)> ShouldCopy)
{
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		for (int32 Index = 0; Index < It->ArrayDim; ++Index)
		{
			::DuplicateObjects(*It, It->ContainerPtrToValuePtr<void>(Memory, Index), Outer, ShouldCopy);
		}
	}
}

UKzGraph* KzGraphEditor::GetGraphAsset(const UEdGraph* Graph)
{
	return Graph ? Graph->GetTypedOuter<UKzGraph>() : nullptr;
}

void KzGraphEditor::SortByFlow(TArray<UEdGraphPin*>& Pins, EKzGraphFlow Flow)
{
	Pins.StableSort([Flow](const UEdGraphPin& A, const UEdGraphPin& B)
	{
		const UEdGraphNode* NodeA = A.GetOwningNode();
		const UEdGraphNode* NodeB = B.GetOwningNode();
		const FIntPoint PosA = Flow == EKzGraphFlow::Horizontal ? FIntPoint(NodeA->NodePosY, NodeA->NodePosX) : FIntPoint(NodeA->NodePosX, NodeA->NodePosY);
		const FIntPoint PosB = Flow == EKzGraphFlow::Horizontal ? FIntPoint(NodeB->NodePosY, NodeB->NodePosX) : FIntPoint(NodeB->NodePosX, NodeB->NodePosY);
		return PosA.X != PosB.X ? PosA.X < PosB.X : PosA.Y < PosB.Y;
	});
}

void KzGraphEditor::GatherTargets(const UEdGraphPin& Output, EKzGraphFlow Flow, TArray<UEdGraphPin*>& OutTargets)
{
	TSet<const UEdGraphNode*> Visited;
	::GatherTargets(Output, Flow, OutTargets, Visited);
}

void KzGraphEditor::StraightenConnections(SGraphEditor& Editor)
{
	const UKzGraph* Asset = GetGraphAsset(Editor.GetCurrentGraph());
	if (!Asset || Asset->GetFlow() != EKzGraphFlow::Vertical)
	{
		Editor.OnStraightenConnections();
		return;
	}

	SGraphPanel* Panel = Editor.GetGraphPanel();
	if (!Panel)
	{
		return;
	}

	// Each selected node moves sideways until its input sits under the output feeding it; top to bottom, so chains follow.
	TArray<UEdGraphNode*> Selected;
	for (UObject* Object : Editor.GetSelectedNodes())
	{
		if (UEdGraphNode* Node = Cast<UEdGraphNode>(Object))
		{
			Selected.Add(Node);
		}
	}
	Selected.Sort([](const UEdGraphNode& A, const UEdGraphNode& B) { return A.NodePosY < B.NodePosY; });

	const FScopedTransaction Transaction(FGraphEditorCommands::Get().StraightenConnections->GetLabel());
	TSet<const UEdGraphNode*> Moved;
	for (UEdGraphNode* Source : Selected)
	{
		for (UEdGraphPin* Output : Source->Pins)
		{
			if (Output->Direction != EGPD_Output)
			{
				continue;
			}

			for (UEdGraphPin* Input : Output->LinkedTo)
			{
				UEdGraphNode* Target = Input ? Input->GetOwningNode() : nullptr;
				if (Target && Target != Source && !Moved.Contains(Target) && Selected.Contains(Target) && AlignPins(*Panel, *Output, *Input))
				{
					Moved.Add(Target);
				}
			}
		}
	}
}

void KzGraphEditor::StraightenPinConnections(SGraphEditor& Editor, UEdGraphPin& Pin, UEdGraphPin* OnlyTo)
{
	SGraphPanel* Panel = Editor.GetGraphPanel();
	if (!Panel)
	{
		return;
	}

	const FScopedTransaction Transaction(FGraphEditorCommands::Get().StraightenConnections->GetLabel());
	const TArray<UEdGraphPin*> Linked = OnlyTo ? TArray<UEdGraphPin*>{ OnlyTo } : Pin.LinkedTo;
	for (UEdGraphPin* Other : Linked)
	{
		if (Other && Other->GetOwningNode() != Pin.GetOwningNode())
		{
			AlignPins(*Panel, Pin, *Other);
		}
	}
}

void KzGraphEditor::ArrangeNodes(SGraphEditor& Editor)
{
	UEdGraph* Graph = Editor.GetCurrentGraph();
	const UKzGraph* Asset = GetGraphAsset(Graph);
	SGraphPanel* Panel = Editor.GetGraphPanel();
	if (!Graph || !Asset || !Panel)
	{
		return;
	}

	TArray<UEdGraphNode*> Nodes;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node && !Node->IsA<UEdGraphNode_Comment>())
		{
			Nodes.Add(Node);
		}
	}
	const int32 Num = Nodes.Num();
	if (Num < 2)
	{
		return;
	}

	TMap<const UEdGraphNode*, int32> IndexOf;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		IndexOf.Add(Nodes[Index], Index);
	}

	TArray<TArray<int32>> Next;
	Next.SetNum(Num);
	for (int32 Index = 0; Index < Num; ++Index)
	{
		for (const UEdGraphPin* Pin : Nodes[Index]->Pins)
		{
			if (Pin->Direction != EGPD_Output)
			{
				continue;
			}
			for (const UEdGraphPin* Linked : Pin->LinkedTo)
			{
				const int32* Target = Linked ? IndexOf.Find(Linked->GetOwningNode()) : nullptr;
				if (Target && *Target != Index)
				{
					Next[Index].AddUnique(*Target);
				}
			}
		}
	}

	// Across is the axis the columns stack their nodes on; along, the flow.
	const bool bVertical = Asset->GetFlow() == EKzGraphFlow::Vertical;
	auto Along = [bVertical](const FVector2f& Vector) { return bVertical ? Vector.Y : Vector.X; };
	auto Across = [bVertical](const FVector2f& Vector) { return bVertical ? Vector.X : Vector.Y; };

	TArray<FVector2f> Positions;
	TArray<FVector2f> Sizes;
	FVector2f Origin(TNumericLimits<float>::Max());
	for (UEdGraphNode* Node : Nodes)
	{
		const FVector2f Position(Node->NodePosX, Node->NodePosY);
		const TSharedPtr<SGraphNode> Widget = Panel->GetNodeWidgetFromGuid(Node->NodeGuid);
		const FVector2f Size = Widget.IsValid() ? FVector2f(Widget->GetDesiredSize()) : FVector2f::ZeroVector;
		Positions.Add(Position);
		Sizes.Add(Size.X > 0.0f && Size.Y > 0.0f ? Size : FVector2f(200.0f, 80.0f));
		Origin = FVector2f::Min(Origin, Position);
	}

	// Depth-first from the roots, first along the flow first; a link back to a node still open closes a loop and is left out.
	TArray<int32> Starts;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		Starts.Add(Index);
	}
	TArray<bool> HasInput;
	HasInput.Init(false, Num);
	for (const TArray<int32>& Targets : Next)
	{
		for (const int32 Target : Targets)
		{
			HasInput[Target] = true;
		}
	}
	Starts.Sort([&](int32 A, int32 B) { return HasInput[A] != HasInput[B] ? !HasInput[A] : Along(Positions[A]) < Along(Positions[B]); });

	TArray<uint8> State;
	State.Init(0, Num);
	TArray<int32> PostOrder;
	TSet<TPair<int32, int32>> Loops;
	for (const int32 Start : Starts)
	{
		if (State[Start] != 0)
		{
			continue;
		}
		TArray<TPair<int32, int32>> Stack;
		Stack.Emplace(Start, 0);
		State[Start] = 1;
		while (!Stack.IsEmpty())
		{
			TPair<int32, int32>& Top = Stack.Last();
			if (Top.Value < Next[Top.Key].Num())
			{
				const int32 Target = Next[Top.Key][Top.Value++];
				if (State[Target] == 1)
				{
					Loops.Add({ Top.Key, Target });
				}
				else if (State[Target] == 0)
				{
					State[Target] = 1;
					Stack.Emplace(Target, 0);
				}
			}
			else
			{
				State[Top.Key] = 2;
				PostOrder.Add(Top.Key);
				Stack.Pop();
			}
		}
	}

	TArray<int32> Layer;
	Layer.Init(0, Num);
	TArray<TArray<int32>> Previous;
	Previous.SetNum(Num);
	for (int32 Order = PostOrder.Num() - 1; Order >= 0; --Order)
	{
		const int32 Node = PostOrder[Order];
		for (const int32 Target : Next[Node])
		{
			if (!Loops.Contains({ Node, Target }))
			{
				Layer[Target] = FMath::Max(Layer[Target], Layer[Node] + 1);
				Previous[Target].Add(Node);
			}
		}
	}

	int32 NumLayers = 0;
	for (const int32 Each : Layer)
	{
		NumLayers = FMath::Max(NumLayers, Each + 1);
	}
	TArray<TArray<int32>> Columns;
	Columns.SetNum(NumLayers);
	for (int32 Index = 0; Index < Num; ++Index)
	{
		Columns[Layer[Index]].Add(Index);
	}

	// Each column starts in the order it has on screen, then takes that of the nodes it links with, back and forth.
	TArray<float> Rank;
	Rank.Init(0.0f, Num);
	for (TArray<int32>& Column : Columns)
	{
		Column.StableSort([&](int32 A, int32 B) { return Across(Positions[A]) < Across(Positions[B]); });
		for (int32 Slot = 0; Slot < Column.Num(); ++Slot)
		{
			Rank[Column[Slot]] = Slot;
		}
	}

	TArray<TArray<int32>> Following;
	Following.SetNum(Num);
	for (int32 Index = 0; Index < Num; ++Index)
	{
		for (const int32 Before : Previous[Index])
		{
			Following[Before].Add(Index);
		}
	}

	auto SortColumn = [&Rank](TArray<int32>& Column, const TArray<TArray<int32>>& Neighbours)
	{
		TArray<float> Keys;
		for (const int32 Node : Column)
		{
			float Sum = 0.0f;
			for (const int32 Neighbour : Neighbours[Node])
			{
				Sum += Rank[Neighbour];
			}
			Keys.Add(Neighbours[Node].IsEmpty() ? Rank[Node] : Sum / Neighbours[Node].Num());
		}
		TArray<int32> Slots;
		for (int32 Slot = 0; Slot < Column.Num(); ++Slot)
		{
			Slots.Add(Slot);
		}
		Slots.StableSort([&Keys](int32 A, int32 B) { return Keys[A] < Keys[B]; });
		TArray<int32> Sorted;
		for (const int32 Slot : Slots)
		{
			Sorted.Add(Column[Slot]);
		}
		Column = MoveTemp(Sorted);
		for (int32 Slot = 0; Slot < Column.Num(); ++Slot)
		{
			Rank[Column[Slot]] = Slot;
		}
	};
	for (int32 Sweep = 0; Sweep < 4; ++Sweep)
	{
		for (int32 Column = 1; Column < NumLayers; ++Column)
		{
			SortColumn(Columns[Column], Previous);
		}
		for (int32 Column = NumLayers - 2; Column >= 0; --Column)
		{
			SortColumn(Columns[Column], Following);
		}
	}

	// Each node lines up with the nodes linking to it, pushed past the one before it in its column.
	constexpr float AlongGap = 96.0f;
	constexpr float AcrossGap = 32.0f;
	TArray<FVector2f> Arranged;
	Arranged.SetNum(Num);
	float ColumnStart = 0.0f;
	for (const TArray<int32>& Column : Columns)
	{
		float ColumnSize = 0.0f;
		float End = -TNumericLimits<float>::Max();
		for (const int32 Node : Column)
		{
			const float Size = Across(Sizes[Node]);
			float Wanted = End == -TNumericLimits<float>::Max() ? 0.0f : End + AcrossGap;
			if (!Previous[Node].IsEmpty())
			{
				float Sum = 0.0f;
				for (const int32 Before : Previous[Node])
				{
					Sum += Across(Arranged[Before]) + Across(Sizes[Before]) * 0.5f;
				}
				Wanted = Sum / Previous[Node].Num() - Size * 0.5f;
			}
			const float Start = End == -TNumericLimits<float>::Max() ? Wanted : FMath::Max(Wanted, End + AcrossGap);
			Arranged[Node] = bVertical ? FVector2f(Start, ColumnStart) : FVector2f(ColumnStart, Start);
			End = Start + Size;
			ColumnSize = FMath::Max(ColumnSize, Along(Sizes[Node]));
		}
		ColumnStart += ColumnSize + AlongGap;
	}

	FVector2f Min(TNumericLimits<float>::Max());
	for (const FVector2f& Position : Arranged)
	{
		Min = FVector2f::Min(Min, Position);
	}

	const float Grid = SNodePanel::GetSnapGridSize();
	const FScopedTransaction Transaction(NSLOCTEXT("KzGraphEditor", "ArrangeNodes", "Arrange Nodes"));
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const FVector2f Position = Arranged[Index] - Min + Origin;
		Nodes[Index]->GetSchema()->SetNodePosition(Nodes[Index], FVector2f(FMath::GridSnap(Position.X, Grid), FMath::GridSnap(Position.Y, Grid)));
	}
}