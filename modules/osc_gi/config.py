def can_build(env, platform):
    # The caches are traced with ray queries through RenderingDevice; the
    # CPU core (geometry preparation, cache bookkeeping) builds everywhere so
    # the module can be tested without a GPU.
    return True


def configure(env):
    pass
