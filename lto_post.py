# The framework appends -fno-lto to the link after extra_script.py's flags; this
# runs after that and puts link-time optimisation back on. See extra_script.py.
Import("env")
env["LINKFLAGS"] = [f for f in env["LINKFLAGS"] if f != "-fno-lto"]
env.Append(LINKFLAGS=["-flto"])