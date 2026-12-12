"""Builds the wheel, and installs it in a new environment, as a user would."""

import subprocess
import sys
import zipfile

import pytest


def run(*command):
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    assert result.returncode == 0, result.stderr
    return result.stdout


@pytest.fixture(scope="module")
def wheel(tmp_path_factory):
    folder = tmp_path_factory.mktemp("dist")
    run("uv", "build", "--wheel", "--out-dir", str(folder))
    [file] = folder.glob("*.whl")
    return file


def test_contents(wheel):
    names = zipfile.ZipFile(wheel).namelist()
    assert "slug/stopwords.txt" in names
    assert not [name for name in names if "test" in name]
    metadata = next(name for name in names if name.endswith("METADATA"))
    text = zipfile.ZipFile(wheel).read(metadata).decode()
    assert "Requires-Dist: text-unidecode" in text
    assert "pytest" not in text


def test_installed(wheel, tmp_path):
    environment = tmp_path / "env"
    run("uv", "venv", "--python", sys.executable, str(environment))
    python = environment / "bin" / "python"
    run("uv", "pip", "install", "--python", str(python), str(wheel))
    assert run(str(environment / "bin" / "slug"), "The Sea") == "sea\n"
    assert run(str(python), "-m", "slug", "--version").startswith("slug ")
