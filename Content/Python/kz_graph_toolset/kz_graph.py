import unreal

import toolset_registry


@unreal.uclass()
class KzGraphToolset(unreal.ToolsetDefinition):
    """Read and build Kz graph assets (combo graphs and the rest of UKzGraph) through UKzGraphEditingLibrary.

    Pins are named by their node and their name: get_pin_names lists them. Edits follow the same rules as
    the mouse and each one is an undo step; a refused edit fails with the reason.
    Saving the asset compiles it.

    Layout, to follow for every node added or moved:
    - Dialogue graphs flow top to bottom, their pins above and below the nodes; combo graphs, left to right.
    - Nodes sit on the big grid squares, 128 units a side. None goes above or to the left of 0,0.
    - The main flow keeps one straight line; only the outputs of a node that branches leave it, each in its own line.
    - Down a vertical flow nodes are 256 units wide, so nodes with the same X are in line; one that many pins make wider is centred with straighten_connections.
    - A wire that would cross nodes goes through reroutes; one that leads back up the graph, through a Go To to a Label or Entry.
    """

    @unreal.ufunction(override=True, meta={'AIIgnore': ''})
    def is_toolset_hidden(self, provider) -> bool:
        """Withholds the whole toolset from a restricted host."""
        return provider.is_restricted()

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.READ)
    @staticmethod
    def get_nodes(graph: unreal.KzGraph) -> list[unreal.KzEdGraphNodeBase]:
        """Returns the graph's nodes, reroutes, Labels and Go To nodes included."""
        return list(unreal.KzGraphEditingLibrary.get_nodes(graph))

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.READ)
    @staticmethod
    def find_entry_node(graph: unreal.KzGraph, entry: unreal.Name) -> unreal.KzEdGraphNode:
        """Returns the node of an entry, such as a combo input tag (Input.Attack)."""
        return unreal.KzGraphEditingLibrary.find_entry_node(graph, entry)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.READ)
    @staticmethod
    def get_pin_names(node: unreal.KzEdGraphNodeBase, outputs: bool) -> list[unreal.Name]:
        """Returns the names of the node's outputs, or of its inputs."""
        return list(unreal.KzGraphEditingLibrary.get_pin_names(node, outputs))

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.READ)
    @staticmethod
    def get_linked_nodes(node: unreal.KzEdGraphNodeBase, output: unreal.Name) -> list[unreal.KzEdGraphNode]:
        """Returns the nodes an output leads to, in link order, through reroutes and Go To nodes."""
        return list(unreal.KzGraphEditingLibrary.get_linked_nodes(node, output))

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.READ)
    @staticmethod
    def get_node_data(node: unreal.KzEdGraphNode) -> str:
        """Returns the node's contents as text, the format set_node_data takes."""
        return node.get_editor_property('node').export_text()

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def set_node_data(node: unreal.KzEdGraphNode, data: str) -> bool:
        """Replaces the node's contents with text in the format get_node_data returns."""
        value = node.get_editor_property('node')
        if not value.import_text(data):
            raise RuntimeError('The text does not read as the node\'s contents: get_node_data shows the format.')
        node.set_editor_property('node', value)
        return True

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def add_node(graph: unreal.KzGraph, node_struct: unreal.ScriptStruct, position: unreal.Vector2D) -> unreal.KzEdGraphNode:
        """Adds a node of a struct the graph takes, with its corner at position."""
        return unreal.KzGraphEditingLibrary.add_node(graph, node_struct, position)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def add_node_for_asset(graph: unreal.KzGraph, asset: unreal.Object, position: unreal.Vector2D) -> unreal.KzEdGraphNode:
        """Adds the node an asset makes when dropped on the graph, such as an attack from an animation montage."""
        return unreal.KzGraphEditingLibrary.add_node_for_asset(graph, asset, position)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def add_reroute(graph: unreal.KzGraph, position: unreal.Vector2D) -> unreal.KzEdGraphNode_Reroute:
        """Adds a dot to bend a wire through: link the output to its In, and its Out to the input."""
        return unreal.KzGraphEditingLibrary.add_reroute(graph, position)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def add_label(graph: unreal.KzGraph, name: unreal.Name, position: unreal.Vector2D) -> unreal.KzEdGraphNode_Label:
        """Adds a place Go To nodes lead to, with a name no other Label or Entry has."""
        return unreal.KzGraphEditingLibrary.add_label(graph, name, position)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def add_go_to(graph: unreal.KzGraph, target: unreal.Name, position: unreal.Vector2D) -> unreal.KzEdGraphNode_GoTo:
        """Adds a node that leads on to a Label or an Entry with no wire across the graph."""
        return unreal.KzGraphEditingLibrary.add_go_to(graph, target, position)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.READ)
    @staticmethod
    def get_node_position(node: unreal.KzEdGraphNodeBase) -> unreal.IntPoint:
        """Returns where the node's top left corner is."""
        return unreal.BlueprintEditorLibrary.get_node_pos(node)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def set_node_position(node: unreal.KzEdGraphNodeBase, position: unreal.IntPoint) -> bool:
        """Moves the node's top left corner to position."""
        with unreal.ScopedEditorTransaction('Move Node'):
            unreal.BlueprintEditorLibrary.set_node_pos(node, position)
        return True

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def straighten_connections(graph: unreal.KzGraph, nodes: list[unreal.KzEdGraphNodeBase]) -> bool:
        """Lines the links between the nodes up along the flow, as Q does. The graph has to be on screen in its editor.

        Not across a node that branches: its targets would pile up under its pins.
        """
        return unreal.KzGraphEditingLibrary.straighten_connections(graph, nodes)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def remove_node(node: unreal.KzEdGraphNodeBase) -> bool:
        """Removes a node and its links, unless the user couldn't delete it either, such as a required entry."""
        return unreal.KzGraphEditingLibrary.remove_node(node)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def link(from_node: unreal.KzEdGraphNodeBase, output: unreal.Name, to_node: unreal.KzEdGraphNodeBase, input: unreal.Name) -> bool:
        """Links an output to an input as dragging a wire would: a pin that takes a single link swaps its old one."""
        return unreal.KzGraphEditingLibrary.link(from_node, output, to_node, input)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def unlink(from_node: unreal.KzEdGraphNodeBase, output: unreal.Name, to_node: unreal.KzEdGraphNodeBase, input: unreal.Name) -> bool:
        """Breaks the link between an output and an input."""
        return unreal.KzGraphEditingLibrary.unlink(from_node, output, to_node, input)

    @toolset_registry.tool_call(mode=unreal.ToolAccessMode.WRITE)
    @staticmethod
    def compile(graph: unreal.KzGraph) -> list[unreal.KzValidationIssue]:
        """Compiles the graph into its asset and returns its problems; any with Error severity means it failed."""
        return list(unreal.KzGraphEditingLibrary.compile(graph))