# mandy readers (copy)

The GTA VI archive, animation and skeleton readers the Hot CofVIe tools use, copied so the tools work without a
mandy checkout.

- **Source:** https://github.com/ProjectLeonida/mandy, `tools/`, commit `a917c54d6aff8c9ef5dda2d8ebf938cb5c693902`.
- **Authors:** the ProjectLeonida mandy contributors.
- **License:** GPL-3.0-or-later; see [LICENSE](LICENSE) (copied from the same commit).

| File | Changes |
|---|---|
| `tools/anim_clips.py`, `anim_index.py`, `skin_streams.py`, `file_mode.py`, `pool_workers.py`, `replace_retry.py`, `report_paths.py`, `zero_span.py` | none (byte for byte) |
| `tools/rpf9_names.py` | none (byte for byte), from the later commit `258c7d7c710d8b82440f3594f493c9deb4739cf5` (last changed in `beb75ec5`): the archive's resource names (models), for `tools/prop_names.py` |
| `tools/vi_skeleton_reader.py` | an excerpt of `tools/anim_glb.py`: the functions `load_resource`, `drawable_at`, `read_skeleton` and the helpers they use, with unchanged bodies; the module header, imports and `ExportError` are new (the rest of `anim_glb.py`, a glTF writer and mesh readers, is not needed) |

mandy's documentation (`docs/animation.md`, `character_skeleton.md` and more) is where the formats these readers
handle are described.

To update: copy the same files from a newer commit, update the commit above, and rerun `tools/test_vi_anim.py`
and `tools/vi_skeleton.py` on your files.
