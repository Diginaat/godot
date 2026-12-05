def can_build(env, platform):
    return True


def configure(env):
    pass


def get_doc_classes():
    return [
        "ECSBatch",
        "ECSComponent",
        "ECSEntity3D",
        "ECSPopulation3D",
        "ECSWorld",
    ]


def get_doc_path():
    return "doc_classes"


def get_icons_path():
    return "icons"
