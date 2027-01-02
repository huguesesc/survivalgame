"""Small cache fixtures and editor contract checks. No network or UE installation."""
import hashlib
import importlib.util
import io
import json
import sys
from pathlib import Path
from unittest.mock import MagicMock

import pytest

from assets import fetch_free_assets as ph

ROOT = Path(__file__).resolve().parents[3]


def entry(name, content=b"sample"):
    return {"size": len(content), "md5": hashlib.md5(content, usedforsecurity=False).hexdigest(),
            "url": "https://dl.polyhaven.org/file/ph-assets/" + name}


def maps():
    return {role: {"2k": {"jpg": entry(role+".jpg")}, "4k": {"jpg": entry("big.jpg")}}
            for role in ("Diffuse", "nor_dx", "nor_gl", "AO", "Rough", "arm")}


def test_dry_run_and_catalog_provenance(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(ph, "_open", lambda url: pytest.fail(url))
    cache = tmp_path / "absent"
    assert ph.main(["--dry-run", "--cache", str(cache)]) == 0
    assert len(json.loads(capsys.readouterr().out)) == len(ph.CATALOG) == 31
    assert ph.main(["--offline-check", "--cache", str(cache)]) == 1
    assert not cache.exists()
    doc = (ROOT / "context/ASSET_PROVENANCE.md").read_text()
    for key in ph.CATALOG:
        assert f"https://polyhaven.com/a/{key}) | CC0 1.0" in doc


def test_cache_pins_sha_and_recovers_corruption_atomically(tmp_path, monkeypatch):
    metadata = json.dumps(maps()).encode()
    calls = []

    def request(url):
        calls.append(url)
        return io.BytesIO(metadata if url.startswith(ph.API) else b"sample")

    monkeypatch.setattr(ph, "_open", request)
    args = ["--cache", str(tmp_path), "--asset", "cliff_side"]
    assert ph.main(args) == 0
    path = tmp_path / "manifest.json"
    manifest = path.read_bytes()
    assert len(calls) == 5
    files = json.loads(manifest)["assets"]["cliff_side"]["files"]
    assert {f["role"] for f in files} == {"Diffuse", "nor_dx", "Rough", "AO"}
    assert all(f["sha256"] == hashlib.sha256(b"sample").hexdigest() for f in files)
    assert ph.main(args) == 0 and path.read_bytes() == manifest and len(calls) == 6
    target = tmp_path / files[0]["path"]
    monkeypatch.setattr(ph, "_open", lambda url: pytest.fail(url))
    assert ph.main(args + ["--offline-check"]) == 0
    target.write_bytes(b"damage")
    assert ph.main(args + ["--offline-check"]) == 1
    monkeypatch.setattr(ph, "_open", lambda url: io.BytesIO(metadata if url.startswith(ph.API) else b"broken"))
    assert ph.main(args) == 1
    assert target.read_bytes() == b"damage" and path.read_bytes() == manifest
    monkeypatch.setattr(ph, "_open", request)
    assert ph.main(args) == 0 and target.read_bytes() == b"sample"
    assert path.read_bytes() == manifest


def test_model_choice_groups_gltf_dependencies_and_hdr():
    data = {"twig_" + k: v for k, v in maps().items()}
    data["twig_alpha"] = {"2k": {"png": entry("alpha.png")}}
    data["fbx"] = {"2k": {"fbx": entry("tree.fbx")}}
    data["gltf"] = {"2k": {"gltf": dict(entry("tree.gltf"), include={"meshes/tree.bin": entry("tree.bin")})}}
    files = ph.select_files("fir_tree_01", data)
    assert {f["role"] for f in files if f["group"] == "twig"} == {"Diffuse", "Alpha", "nor_dx", "AO", "Rough"}
    assert [f["path"] for f in files if f["role"] == "model"] == ["fir_tree_01/tree.fbx"]
    del data["fbx"]
    files = ph.select_files("fir_tree_01", data)
    assert any(f["path"] == "fir_tree_01/meshes/tree.bin" for f in files)
    hdr = {"hdri": {"2k": {"exr": entry("sky.exr"), "hdr": entry("sky.hdr")}}}
    assert ph.select_files("aarfontein_dawn", hdr)[0]["path"].endswith(".hdr")
    with pytest.raises(ValueError):
        ph._path(Path.cwd(), "fir_tree_01", "fir_tree_01/../../outside")


@pytest.fixture
def importer(monkeypatch):
    ue = MagicMock()
    ue.Name = str
    ue.EditorAssetLibrary.does_asset_exist.return_value = False
    ue.MaterialEditingLibrary.create_material_expression.side_effect = lambda mat, kind, x, y: MagicMock(kind=kind)
    monkeypatch.setitem(sys.modules, "unreal", ue)
    path = ROOT / "unreal/Content/Python/import_free_assets.py"
    spec = importlib.util.spec_from_file_location("import_free_assets", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module, ue


@pytest.mark.parametrize("role, mode", [("Diffuse", "TC_DEFAULT"), ("nor_dx", "TC_NORMALMAP"),
                                        ("nor_gl", "TC_NORMALMAP"), ("AO", "TC_MASKS"), ("Rough", "TC_MASKS")])
def test_texture_import_flags_and_idempotence(importer, role, mode, monkeypatch):
    imp, ue = importer
    load = MagicMock()
    monkeypatch.setattr(imp, "_import", load)
    source = Path("test.jpg")
    tex = imp._texture(source, "cliff_side", role, False)
    tex.set_editor_property.assert_any_call("srgb", role == "Diffuse")
    tex.set_editor_property.assert_any_call("compression_settings", getattr(ue.TextureCompressionSettings, mode))
    tex.set_editor_property.assert_any_call("flip_green_channel", role == "nor_gl")
    ue.EditorAssetLibrary.does_asset_exist.return_value = True
    imp._texture(source, "cliff_side", role, False)
    load.assert_called_once()
    imp._texture(source, "cliff_side", role, True)
    assert load.call_count == 2


def test_masked_master_and_terrain_graph(importer):
    imp, ue = importer
    maps = {key: key for key in ("Normal", "Diffuse", "AO", "Rough")}
    mat = imp._master(maps, True, False)
    mat.set_editor_property.assert_any_call("blend_mode", ue.BlendMode.BLEND_MASKED)
    edit = ue.MaterialEditingLibrary
    outputs = {c.args[2] for c in edit.connect_material_property.call_args_list}
    assert ue.MaterialProperty.MP_OPACITY_MASK in outputs
    edit.reset_mock()
    nodes = []
    edit.create_material_expression.side_effect = lambda *a: nodes.append(MagicMock()) or nodes[-1]
    imp._terrain(dict.fromkeys(ph.TERRAIN, maps), False)
    kinds = [c.args[1] for c in edit.create_material_expression.call_args_list]
    assert ue.MaterialExpressionVertexNormalWS in kinds
    assert ue.MaterialExpressionVertexInterpolator in kinds
    assert ue.MaterialExpressionWorldPosition in kinds
    assert kinds.count(ue.MaterialExpressionTextureSample) == 26
    assert edit.connect_material_property.call_count == 4
    code = [c.args[1] for node in nodes for c in node.set_editor_property.call_args_list if c.args[0] == "code"]
    assert len(code) == 9 and not any("sin(" in c for c in code)
    assert "return P.xy / 450.;" in code and any(c.endswith("/ 2100.;") for c in code)
    assert sum("DryM" in c for c in code) == 1  # only color mixes the rotated scale


@pytest.mark.parametrize("key, nanite", [("island_tree_01", False), ("namaqualand_boulder_02", True)])
def test_fbx_import_and_material_slots(importer, monkeypatch, key, nanite):
    imp, ue = importer
    load = MagicMock()
    monkeypatch.setattr(imp, "_import", load)
    mesh = load.return_value
    slot = MagicMock()
    slot.get_editor_property.return_value = key + "_leaves"
    mesh.get_editor_property.side_effect = {"static_materials": [slot], "nanite_settings": MagicMock()}.__getitem__
    ue.get_editor_subsystem.return_value.set_lods.return_value = 4
    imp._model(Path("model.fbx"), key, {"": "trunk", "leaves": "leaves"}, False)
    opts = load.call_args.args[-1]
    props = opts.get_editor_property("static_mesh_import_data").set_editor_property
    props.assert_any_call("combine_meshes", True)
    props.assert_any_call("auto_generate_collision", True)
    props.assert_any_call("build_nanite", nanite)
    mesh.set_material.assert_called_once_with(0, "leaves")
    assert ue.get_editor_subsystem.return_value.set_lods.called == (not nanite)
    if not nanite:
        assert [c.kwargs["percent_triangles"] for c in ue.StaticMeshReductionSettings.call_args_list] == [
            .04, .025, .008, .002]


def test_asphalt_is_charcoal_with_fine_grain(importer, monkeypatch):
    imp, _ = importer
    roles = ("Diffuse", "nor_dx", "Rough", "AO")
    files = [dict(path=role, role=role, group="") for role in roles]
    monkeypatch.setattr(ph, "verify_cache", lambda cache: {"assets": {
        key: {"files": files} for key in (*ph.ROADS, "clay_roof_tiles")}})
    monkeypatch.setattr(imp, "_texture", lambda *args: "texture")
    instance = MagicMock()
    monkeypatch.setattr(imp, "_instance", instance)
    imp.run(Path("cache"))
    looks = {c.args[0]: c.args[4:] for c in instance.call_args_list}
    assert looks == {**dict.fromkeys(ph.ROADS, ((.38, .40, .44), .52)), "clay_roof_tiles": ((1., 1., 1.), .5)}
