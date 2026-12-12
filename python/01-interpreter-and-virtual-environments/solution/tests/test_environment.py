"""Runs the scripts of the folder where you start pytest, as a user would."""

import shutil
import subprocess
import sys


def run(*arguments, python=sys.executable):
    return subprocess.run([python, *arguments], capture_output=True, text=True, check=False)


def test_fortune():
    result = run("fortune.py")
    assert result.returncode == 0, result.stderr
    assert "^__^" in result.stdout
    assert "random numbers" not in result.stdout


def test_requirements_have_the_installed_version():
    installed = run(
        "-c", "from importlib.metadata import version; print(version('cowsay'))"
    )
    with open("requirements.txt") as file:
        assert f"cowsay=={installed.stdout.strip()}" in file.read().splitlines()


def test_envinfo_in_the_environment():
    lines = run("envinfo.py").stdout.splitlines()
    assert lines[0].split() == ["python", sys.version.split()[0]]
    assert lines[1].split() == ["executable", sys.executable]
    assert lines[2].split() == ["environment", sys.prefix]
    assert len(lines) == 3


def test_envinfo_outside(tmp_path):
    base = run("-c", "import sys; print(sys._base_executable)").stdout.strip()
    lines = run("envinfo.py", python=base).stdout.splitlines()
    assert lines[2].split() == ["environment", "none"]


def test_envinfo_finds_hidden_modules(tmp_path):
    shutil.copy("envinfo.py", tmp_path)
    for name in ("queue.py", "my_queue.py", "email.py"):
        (tmp_path / name).touch()
    lines = run(str(tmp_path / "envinfo.py")).stdout.splitlines()
    assert lines[3:] == ["hides a module: email.py", "hides a module: queue.py"]
