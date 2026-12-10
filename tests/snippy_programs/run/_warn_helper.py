# A module of its own for warnings_cases.py: its warnings come from here, with this module's name
# and registry.
import warnings

def here(text, category=UserWarning):
    warnings.warn(text, category)

def caller(text, level=2):
    warnings.warn(text, stacklevel=level)

def through(text, level):
    return caller(text, level)

def skipping(text, level=1):
    warnings.warn(text, stacklevel=level, skip_file_prefixes=(__file__,))

def skipping_deep(text, level=1):
    return skipping(text, level)
