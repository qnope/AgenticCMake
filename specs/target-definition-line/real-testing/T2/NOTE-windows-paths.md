# Note

The quoted argument `"esc \" ) quoted.txt"` of `far/CMakeLists.txt` (in `proj/` and
`proj_linked/`) named a source file whose name holds a `"`, which Windows forbids, so
the CI checkout failed. It is now `"esc \) quoted.txt"`: still an escape and a `)`
inside a quoted argument. The screenshots were taken with the former text.
