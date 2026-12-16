import importlib.util

if importlib.util.find_spec('toolset_registry'):
    import kz_graph_toolset
    kz_graph_toolset._registration.register()