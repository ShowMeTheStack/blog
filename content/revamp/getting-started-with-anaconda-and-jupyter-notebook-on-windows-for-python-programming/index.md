---
title: "Setting Up Python for Machine Learning: Environments, conda and Jupyter"
slug: "getting-started-with-anaconda-and-jupyter-notebook-on-windows-for-python-programming"
date: "2024-12-10T05:19:44.284Z"
updated: "2026-12-14"
description: "A working Python setup for machine learning on Windows, macOS or Linux: one environment per project with venv or conda, pinned versions that others can rebuild, and Jupyter notebooks in the browser or in VS Code."
tags: [python, machine-learning, virtual-environments, venv, pip, conda, miniforge, anaconda, jupyter, jupyterlab, vscode]
series: "Machine Learning with Python"
series_order: 3
teaches: [python-install-options, virtual-environments-venv, conda-package-manager, conda-environments, miniforge-conda-forge, pinning-and-lockfiles, jupyter-notebook-vs-jupyterlab, jupyter-kernel, cell-types-code-markdown, command-vs-edit-mode, jupyter-shortcuts, notebook-export, vscode-notebooks, anaconda-distribution, anaconda-prompt-powershell]
mentions: [uv, pip, ipykernel, nbconvert, wsl, path-variable, transitive-dependencies]
prerequisites: []
merged_from: [getting-started-with-anaconda-and-jupyter-notebook-on-windows-for-python-programming]
---

The programs in this series use NumPy, pandas and scikit-learn, and most readers will try them in a Jupyter notebook. This chapter sets up that toolchain once, in a way that keeps working when you start a second project. It covers the three decisions every Python user makes sooner or later: where Python comes from, where the packages go, and how to write code in notebooks without being misled by them.

Everything here works on Windows, macOS and Linux. Where the commands differ, the chapter gives each form. You need a terminal; [the GNU/Linux command line](/introduction-to-the-gnulinux-command-line) chapter covers the basics. On Windows you can also work inside WSL, as described in [the first C chapter](/your-first-steps-into-c-programming#install-wsl), and then follow the Linux instructions.

## One environment per project {#why-environments}

Python finds installed packages in a folder called `site-packages` that belongs to one Python interpreter. If every project installs into that one folder, the projects share a single copy of each package. Suppose project A was written for pandas 2.2 and project B needs pandas 3.0. Upgrading pandas for B changes the only copy there is, and A may stop working. Nothing warns you; you find out when A's program fails months later.

A **virtual environment** solves this by giving each project its own `site-packages`. The environment is a folder, usually inside the project, holding a link to (or a copy of) a Python interpreter plus every package the project installed. Project A's environment keeps pandas 2.2 and project B's keeps pandas 3.0, and neither can see the other's.

![Two panels. Top, one shared Python: project A needs pandas 2.2 and project B needs pandas 3.0, but both use the same site-packages folder, which can hold only one pandas, so one of them breaks. Bottom, one environment per project: project-a has its own .venv folder with Python and pandas 2.2, project-b has its own .venv folder with Python and pandas 3.0.](figures/env-isolation.svg)

*Figure 1. A shared site-packages folder holds one version of each package; an environment per project holds one per project.*

Activating an environment changes nothing deep. The activation script puts the environment's own folder of programs at the front of the `PATH` variable, so that typing `python` or `pip` finds the environment's copies first, and it changes the prompt to show the environment's name. You can skip activation entirely and call the environment's interpreter by its path; the effect is the same.

Two further rules follow from this picture. First, leave the operating system's own Python alone. macOS and most Linux distributions use their Python for system tools, and recent Debian and Ubuntu releases refuse `pip install` into it with an error called `externally-managed-environment`. Second, treat an environment as disposable. It records absolute paths, so it breaks when you move or rename the folder, and you rebuild it from a list of requirements instead of copying it to another machine.

## Getting a Python interpreter {#install-options}

There are two families of installers. The first gives you a plain Python and you add packages with pip; the second gives you conda, which brings its own Python.

| Source | What you get | Notes |
|---|---|---|
| python.org (Windows, macOS) | the official interpreter and pip | On Windows, python.org now offers the Python install manager (also in the Microsoft Store); it provides the `python` and `py` commands, and `py install 3.14` adds a version. The older full installer, deprecated since 3.14, is the one with the "Add python.exe to PATH" box. |
| Homebrew (macOS), the distribution's packages (Linux) | the same interpreter, managed by the system's package tool | On Debian and Ubuntu, install the `python3-venv` package as well, or `venv` cannot create environments. |
| uv | a fast replacement for pip and venv that can also download Python itself | `uv venv` and `uv pip install` mirror the commands below. |
| Miniforge, Miniconda, Anaconda Distribution | conda plus its own Python, installed in your home folder | Covered in [the conda section](#conda). |

On Windows, typing `python` before any Python is installed opens the Microsoft Store. That is an "app execution alias", a placeholder Windows ships. Installing the Python install manager replaces it with real `python` and `py` commands. If `python` still opens the Store, open Manage app execution aliases in Settings and check that the Python install manager entries ("Python (default)") are switched on.

The interpreter is only a starting point. Whatever you install, you will create a separate environment for each project and install the libraries there, never into the interpreter you downloaded.

## Virtual environments with venv and pip {#venv}

Python ships with the `venv` module, which creates environments. In a project folder, the usual name for the environment is `.venv`. The commands below create one on Linux, look inside it, activate it, and test it.

```sh title="venv-demo"
python3 -m venv .venv      # create the environment .venv
ls .venv                   # what is inside it
source .venv/bin/activate  # activate (macOS, Linux)
python -c "import sys; print(sys.prefix != sys.base_prefix)"
python -m pip list         # a new environment: only pip
python -c "import numpy"   # numpy is not there yet
deactivate                 # back to the Python before
```

> [!REALRUN] On a real machine
> On a Linux server with Python 3.14, the commands print this. The environment folder has `bin` for programs, `lib` for `site-packages` (`lib64` is a link to it) and `pyvenv.cfg`, which names the interpreter the environment was made from.
>
> ```text output-of="venv-demo"
> bin
> include
> lib
> lib64
> pyvenv.cfg
> True
> Package Version
> ------- -------
> pip     25.1.1
> Traceback (most recent call last):
>   File "<string>", line 1, in <module>
>     import numpy
> ModuleNotFoundError: No module named 'numpy'
> ```

The line `True` is the test for being inside a virtual environment: `sys.prefix` is the environment's folder, while `sys.base_prefix` still points at the Python it was made from. The failed import shows the isolation working. numpy is installed for this machine's main Python, but the new environment cannot see it.

On Windows the environment has a `Scripts` folder instead of `bin`, and the activation command depends on the shell.

| Shell | Activate | Run without activating |
|---|---|---|
| bash or zsh (macOS, Linux, WSL) | `source .venv/bin/activate` | `.venv/bin/python` |
| PowerShell (Windows) | `.venv\Scripts\Activate.ps1` | `.venv\Scripts\python.exe` |
| Command Prompt (Windows) | `.venv\Scripts\activate.bat` | `.venv\Scripts\python.exe` |

If PowerShell answers that running scripts is disabled on this system, its execution policy forbids the activation script. Run `Set-ExecutionPolicy` once with `-Scope CurrentUser` and the policy `RemoteSigned`. This changes the setting for your account only and needs no administrator rights.

With the environment active, `python -m pip install` followed by `numpy pandas scikit-learn jupyterlab` installs what this series needs. Writing `python -m pip` instead of plain `pip` is a habit worth keeping: it runs the pip that belongs to whichever `python` you are using, so the packages cannot land in another interpreter by accident.

<Quiz id="q1" />

## Recording an environment: pins and lock files {#pinning}

An environment is disposable only if you can rebuild it, which means writing down what it contains. The common format is a text file named `requirements.txt` with one package per line, and pip installs the whole list with `pip install -r requirements.txt`.

Each line can constrain the version. `pandas==3.0` pins one exact release and refuses even a bug-fix release after it, `numpy>=2.0` accepts anything from 2.0 upwards, and the compatible-release form `numpy~=2.3` accepts 2.3 and any later 2.x release but not 3.0. A file of loose constraints says what the project is known to work with; a file of exact pins says precisely what was installed.

The packages you ask for are not all the packages you get. Installing scikit-learn also installs the libraries it depends on: NumPy, SciPy, joblib, narwhals and threadpoolctl. These **transitive dependencies** change between installs unless something pins them too. `pip freeze > requirements.txt` writes every installed package with an exact `==` pin, transitive ones included, which is the simplest way to record a working state.

A **lock file** goes one step further. It lists every package, direct and transitive, at an exact version and usually with a hash of each downloaded file, so a later install either produces the same bytes or fails. The usual arrangement keeps two files: a short one you edit by hand with the packages you actually use, and a generated lock file that tools such as `pip-compile` (from pip-tools) or `uv lock` produce from it. You change the first, regenerate the second, and commit both.

> [!DEEPER] Going deeper
> A frozen list is tied to the platform it was made on. Some packages exist only on one operating system, and some depend on others only on certain platforms, so a list frozen on Linux may fail on Windows. Lock tools solve this by resolving for several platforms at once and recording the platform conditions. This is also why pinning only the top-level packages is not enough for reproducibility: two installs a month apart can resolve a different SciPy for the same scikit-learn pin. The strongest form of reproducibility packs the operating system as well, in a container image, which the [Docker chapter](/reproducible-ml-environments-with-docker) builds.

<Quiz id="q2" />

## conda, Miniforge and Anaconda {#conda}

pip installs Python packages, and many of them include compiled code as prebuilt files called wheels. **conda** is a different package manager with a wider scope: it installs any software, Python or not, into environments it manages. A conda environment can hold its own Python interpreter, a BLAS library for fast linear algebra, a C compiler or the CUDA runtime, all as conda packages. That matters when a library needs system software that pip cannot install, and it is why conda became popular in scientific computing.

conda downloads packages from **channels**. Two matter in practice. The `defaults` channel is Anaconda's own repository. **conda-forge** is a community channel with a very large collection of packages, built openly by volunteers.

Three installers bring conda:

- **Miniforge**, from the conda-forge community, installs conda with conda-forge as the only channel, and includes mamba, a faster compatible front end.
- **Miniconda**, from Anaconda, installs conda, Python and a handful of basic packages, and uses the `defaults` channel.
- **Anaconda Distribution**, also from Anaconda, installs conda with several hundred packages already in the base environment, together with Anaconda Navigator, a graphical launcher for Jupyter and other tools.

Anaconda's terms of service decide who may use its repository free of charge: individuals for personal, non-commercial work, eligible academic and non-profit institutions, and companies with 200 or fewer employees and contractors. A company above 200 needs a paid subscription. The terms cover Anaconda's installers and the `defaults` channel. The conda program itself is open source, and Miniforge uses only conda-forge, a community channel that is free for everyone, and never the `defaults` channel, so it is the usual choice when the licence question would otherwise arise.

The conda commands mirror the venv workflow:

```sh title="conda-env"
conda create --name ml python=3.13 numpy pandas scikit-learn jupyterlab
conda activate ml
conda install matplotlib
conda env export --from-history > environment.yml
conda deactivate
conda env create --file environment.yml --name ml-copy
conda env list
```

The first line creates an environment called `ml` with its own Python and four packages, and `conda activate ml` switches to it. conda environments live in the `envs` folder of the conda installation rather than in the project, and you refer to them by name.

`conda env export` writes the environment to a YAML file. Without options it lists every package with its exact version and build string, which is a faithful record for the same platform but often fails elsewhere. With `--from-history` it lists only the packages you asked for by name, which carries across platforms but pins nothing you did not pin yourself. The `conda-lock` tool produces real lock files for several platforms.

Three habits keep conda environments healthy. Do your work in named environments and leave the `base` environment for conda itself. Install everything you can with conda first and use pip only for what conda lacks, because conda does not track what pip installs and may later overwrite it. And do not mix channels casually in one environment, since packages from `defaults` and conda-forge are built differently.

> [!NOTE]
> A conda environment is a full Python installation, not a venv, so inside one `sys.prefix` and `sys.base_prefix` are equal. conda signals the active environment through the variable `CONDA_DEFAULT_ENV` instead, which the check program at the end of this chapter prints. The variable describes the shell that activated an environment. A notebook kernel inherits it from the Jupyter server, so in a notebook trust the interpreter line: a conda environment's Python lives in its `envs/<name>` folder.

<Quiz id="q3" />

### Anaconda Prompt and PowerShell on Windows {#windows-shells}

The Windows installers of Anaconda, Miniconda and Miniforge offer an installation for "Just Me" or for all users. Choose "Just Me": it installs into your home folder and needs no administrator rights. The installer also offers to add conda to `PATH` and marks that option as not recommended, because it puts conda's Python ahead of any other Python on the system. Leave it unticked.

Without that option, an ordinary PowerShell window does not know the `conda` command. The installer therefore adds **Anaconda Prompt** (Miniforge Prompt for Miniforge) to the Start menu: a Command Prompt window in which conda is already set up, showing `(base)` before the prompt. Anaconda also adds an Anaconda PowerShell Prompt, the same thing for PowerShell. To use conda in PowerShell as well, run `conda init powershell` once from that prompt. It adds a few lines to your PowerShell profile, which is a script, so the execution policy from [the venv section](#venv) must allow it. Close and reopen PowerShell, and `conda activate ml` works there too. None of these steps needs PowerShell to run as administrator.

On macOS and Linux there is no Anaconda Prompt. The installer offers to run `conda init` for your shell, after which every new terminal knows conda.

## Jupyter: server, kernels and notebooks {#jupyter}

A Jupyter notebook mixes code, its output and explanatory text in one document, and runs the code a cell at a time. That makes it well suited to exploring data, where each step depends on what the previous output showed. It helps to know that a notebook involves four separate pieces.

![A vertical diagram. At the top, the browser shows the Jupyter Notebook or JupyterLab page. It talks to the Jupyter server, a program running on the same computer at a localhost address. The server reads and writes the notebook file analysis.ipynb, which is a JSON file on disk, and it starts one kernel per open notebook; two kernels are shown, one running the Python of environment ml and one running the Python of environment cv.](figures/jupyter-pieces.svg)

*Figure 2. The browser shows the notebook, the server reads and writes files, and each kernel is a separate Python process that runs the code.*

- The **notebook file**, with the extension `.ipynb`, stores the cells and their outputs.
- The **front end** is the page in the browser: either Jupyter Notebook or JupyterLab.
- The **Jupyter server** is a program you start from a terminal. It serves the page, reads and writes notebook files, and starts kernels.
- A **kernel** is a separate process that runs the code of one notebook. For Python it is an interpreter from some environment, with the `ipykernel` package installed in it.

You start the server with `jupyter lab` or `jupyter notebook` from the project folder, in a terminal where the project's environment is active. It opens the browser at an address on `localhost`, which is your own computer, with a long secret token in the link that keeps other users of the machine out. The file browser on the page starts at the folder you started from. Keep the server on `localhost`; starting it with an option that listens on all network interfaces makes your files and a Python prompt reachable from the network.

**Notebook or Lab.** Jupyter Notebook 7, released in July 2023, is built from the same components as JupyterLab 4 and shares its server. The two differ in layout. Notebook shows one document per browser tab with a separate tab for the file list, while JupyterLab is a workspace with a file browser on the side, tabs for notebooks, terminals and text files, and panels you can place side by side. They open the same files, so you can switch freely; the examples in this series work in either.

### Which Python a kernel runs {#kernels}

The kernel decides which Python, and therefore which packages, your code sees. If you install Jupyter into the project's environment and start it there, the default kernel, called `python3`, is that environment's interpreter, and everything matches.

Some people install Jupyter once and use it with many environments. Then each environment must be registered as a kernel: install `ipykernel` into it, and run the registration command from inside the environment.

```sh title="kernel-register"
python -m pip install ipykernel
python -m ipykernel install --user --name ml --display-name "Python (ml)"
jupyter kernelspec list
```

The registration writes a small kernel description that holds the path of this environment's Python. The new kernel appears under the name "Python (ml)" in the launcher and in Kernel, Change Kernel, and `jupyter kernelspec list` shows every registered kernel with its folder. conda users can install the `nb_conda_kernels` package into the environment that runs Jupyter, which lists every conda environment that has `ipykernel` without registering each one.

The most common setup problem follows from this picture: a package installs without error, but `import` in the notebook fails. The package went into one Python and the kernel runs another. Inside a notebook, `%pip install pandas` installs into the kernel's own environment, whereas `!pip install pandas` runs whichever `pip` comes first on the `PATH` the kernel inherited from the server, which may belong to a different Python. To see which interpreter a kernel runs, evaluate `sys.executable` after `import sys`. After installing or upgrading a package that was already imported, restart the kernel so that the new version is loaded.

<Quiz id="q4" />

## Cells, modes and the hidden state {#cells}

A notebook is a list of cells of two main types. A **code cell** holds code that the kernel runs; its output appears below it. A **Markdown cell** holds formatted text: headings start with `#`, `*word*` gives italics, and mathematics goes between dollar signs, so `$E = mc^2$` shows the formula inline and `$$ ... $$` shows it on its own line. Running a Markdown cell renders it. A rarely used third type, the raw cell, passes its text through unchanged.

A code cell shows the value of its last line when that line is an expression. A cell containing `2 + 3` therefore displays `5` without a `print`, with the label `[1]:` beside both the cell and its output (the classic notebook and the IPython shell write `In [1]:` and `Out[1]:`). Only the last expression is displayed; use `print` for anything earlier in the cell. The number in the brackets is the **execution count**: the kernel numbers each run, so the counts show the order in which cells ran, which need not be the order on the page.

That order matters, because the kernel is one long-running Python process whose variables survive from cell to cell. Running cells out of order, or editing a cell and running it again, leaves the kernel in a state no top-to-bottom reading of the notebook explains. The program below models a kernel as one dictionary of variables shared by three cells. Each cell is a string of code, and `exec(code, kernel)` runs that string with the dictionary `kernel` holding its variables, so a name assigned in one cell stays there for the cells that run after it.

```python title="kernel-state"
kernel = {}  # the kernel's memory: one namespace for all cells
cells = {1: "x = 10", 2: "y = x * 2", 3: "x = 1"}


def run(n):
    exec(cells[n], kernel)


for n in [1, 2, 3]:  # Run All: top to bottom
    run(n)
print("top to bottom:            y =", kernel["y"])

run(2)  # now run cell 2 again by itself
print("after re-running cell 2:  y =", kernel["y"])

kernel = {}  # Restart Kernel: everything is forgotten
try:
    run(2)
except NameError as err:
    print("after a restart, cell 2: ", err)
```

```text output-of="kernel-state"
top to bottom:            y = 20
after re-running cell 2:  y = 2
after a restart, cell 2:  name 'x' is not defined
```

Read top to bottom, the notebook says `y` is 20. After cell 2 runs again, the page still shows the same three cells, yet `y` is 2, because cell 3 had already changed `x` to 1. After a restart the kernel has forgotten everything and cell 2 fails on its own. Before you trust or share a notebook, use Kernel, Restart Kernel and Run All Cells: if the notebook still gives the same results, they follow from the cells on the page.

<Quiz id="q5" />

### Command mode and edit mode {#modes}

Keyboard shortcuts in Jupyter depend on the mode. In **edit mode** the cursor is inside a cell and keys type text. In **command mode** the cell is selected as a whole, marked by a coloured bar at its left edge, and single keys act on cells. Esc switches from edit mode to command mode, and Enter switches back.

![Two boxes, one above the other. Top, command mode: the selected cell has a coloured bar at its left edge and single keys act on whole cells, for example A and B insert a cell above and below, D D deletes, M makes a Markdown cell and Y a code cell. Bottom, edit mode: the cursor is inside the cell and keys type text, with Tab completing a name. An arrow labelled Enter goes down from command mode to edit mode and an arrow labelled Esc goes back up. Below the boxes: Shift+Enter runs the cell from either mode.](figures/modes.svg)

*Figure 3. Esc and Enter move between the two modes; Shift+Enter runs a cell from either.*

| Keys | Mode | Effect |
|---|---|---|
| Shift+Enter | either | run the cell and select the next one (a new cell at the end) |
| Ctrl+Enter | either | run the cell and stay on it |
| Alt+Enter | either | run the cell and insert a new cell below |
| A, B | command | insert a cell above or below |
| D, D | command | delete the cell (press D twice); Z undoes |
| X, C, V | command | cut, copy and paste cells |
| M, Y | command | make the cell Markdown or code |
| I, I | command | interrupt the kernel |
| `0`, `0` | command | restart the kernel |
| Tab | edit | complete a name |
| Shift+Tab | edit | show the signature and documentation of the function at the cursor |
| Ctrl+S | either | save (Cmd+S on a Mac) |

The commonest surprise is typing a letter in command mode and changing a cell instead of the text: pressing M while meaning to type it turns the cell into Markdown. Press Enter to get into the cell before typing. Every command also has a menu entry, and Ctrl+Shift+C opens a searchable command palette in JupyterLab and Notebook 7.

<Quiz id="q6" />

## Saving, exporting and shutting down {#export}

Jupyter saves automatically every few minutes, and Ctrl+S saves at once. The file is plain JSON, which the following program shows by building a small notebook with the `nbformat` library that Jupyter itself uses, saving it, and reading it back as JSON.

```python title="notebook-json"
import json

import nbformat
from nbformat.v4 import new_code_cell, new_markdown_cell, new_notebook

nb = new_notebook()
nb.metadata["kernelspec"] = {"name": "python3", "language": "python",
                             "display_name": "Python 3 (ipykernel)"}
nb.cells = [new_markdown_cell("## Energy\nEinstein wrote $E = mc^2$."),
            new_code_cell("m = 2\nc = 3\nm * c**2")]
nbformat.write(nb, "energy.ipynb")  # what Save does

with open("energy.ipynb") as f:  # plain JSON
    data = json.load(f)
print("keys:", sorted(data))
print("format:", data["nbformat"], "kernel:", data["metadata"]["kernelspec"]["name"])
for cell in data["cells"]:
    first = cell["source"][0].rstrip()
    print(f"{cell['cell_type']:8}", repr(first),
          "count:", cell.get("execution_count", "-"),
          "outputs:", cell.get("outputs", "-"))
```

```text output-of="notebook-json"
keys: ['cells', 'metadata', 'nbformat', 'nbformat_minor']
format: 4 kernel: python3
markdown '## Energy' count: - outputs: -
code     'm = 2' count: None outputs: []
```

The file records the format version (`nbformat` is 4), the kernel the notebook expects, and the cells in order. The code cell has an execution count of `None` and no outputs because it has never run. Once you run it in Jupyter and save, the count becomes 1 and the outputs list holds the result, 18, stored in the file. Stored outputs are convenient for readers, but they also make notebooks large and their changes hard to review, so many teams clear all outputs (Edit, Clear Outputs of All Cells) before committing a notebook to version control.

To share results with someone who does not run Jupyter, export the notebook. In Notebook 7 and JupyterLab the menu is File, Save and Export Notebook As, with these formats among others:

- **HTML**, a single web page with the code and its outputs, readable in any browser;
- **PDF**, which needs a LaTeX installation, or **WebPDF**, which needs a headless browser instead;
- **Executable Script**, a `.py` file with the code cells, the Markdown turned into comments and the outputs dropped;
- **Markdown**, for documentation sites.

The same conversions run from a terminal with `jupyter nbconvert --to html demo.ipynb` or `--to script`, and adding `--execute` runs the notebook from top to bottom first, which is a good test that it still works.

To stop a notebook's kernel, use File, Close and Shut Down Notebook; the Running page lists the kernels still alive. To stop the server itself, use File, Shut Down, or press Ctrl+C in the terminal that started it. Tutorials written for the classic Notebook 6 use older names for two of these menus: Download As for Save and Export Notebook As, and Close and Halt for Close and Shut Down Notebook.

<Quiz id="q7" />

## Notebooks in VS Code {#vscode}

Visual Studio Code opens `.ipynb` files directly once its Python and Jupyter extensions are installed. It starts kernels itself, so no Jupyter server or browser is involved, and only the environment that runs the code needs `ipykernel` (VS Code offers to install it). The button at the top right of a notebook, Select Kernel, lists the virtual environments and conda environments it finds; pick the project's `.venv` there. The cells, the execution counts and the command-mode shortcuts above work the same way.

VS Code adds a debugger that steps through a cell, and a variables view that lists what the kernel holds, which makes hidden state visible. It also offers a middle ground between scripts and notebooks: in an ordinary `.py` file, a line `# %%` starts a cell that can be run on its own into an interactive window. The file stays a plain script that is easy to review in version control and to run from a terminal, while you still explore it cell by cell.

## Checking the setup {#check}

When something fails, the first question is which Python is running and what it has installed. The following program answers that, and it is worth running both in a terminal and in a notebook cell, since the two can disagree.

```python title="check-env"
import os
import sys
from importlib.metadata import PackageNotFoundError, requires, version

print("Python     ", sys.version.split()[0])
print("interpreter", sys.executable)
print("venv       ", sys.prefix != sys.base_prefix)
print("conda env  ", os.environ.get("CONDA_DEFAULT_ENV", "none"))
for name in ["numpy", "pandas", "scikit-learn", "scipy", "matplotlib", "ipykernel"]:
    try:
        print(f"{name:12}", version(name))
    except PackageNotFoundError:
        print(f"{name:12}", "not installed")
needs = [r.split(";")[0] for r in requires("scikit-learn") if "extra" not in r]
print("scikit-learn needs:", ", ".join(needs))
```

> [!REALRUN] On a real machine
> On the Linux server that runs this series' programs, which has the libraries but no Jupyter, the program prints the lines below. It uses the server's main Python, so neither kind of environment is active, and `ipykernel` is reported as missing. In your project environment you should see an interpreter path inside the project's environment (a venv line that is true, or a path under the conda environment's folder), and a version for every package.
>
> ```text output-of="check-env"
> Python      3.14.4
> interpreter /usr/bin/python3
> venv        False
> conda env   none
> numpy        2.3.5
> pandas       3.0.5
> scikit-learn 1.9.0
> scipy        1.18.0
> matplotlib   3.11.0
> ipykernel    not installed
> scikit-learn needs: numpy>=1.24.1, scipy>=1.10.0, joblib>=1.4.0, narwhals>=2.0.1, threadpoolctl>=3.5.0
> ```

The last line lists the transitive dependencies from [the section on pins](#pinning), with the lowest version of each that this scikit-learn accepts. If the program's output in a notebook differs from its output in the terminal, the notebook's kernel runs another interpreter: change the kernel, or register the project's environment as shown in [the kernel section](#kernels).

As a last exercise, create a project folder with its own environment, install the packages this series uses, freeze them into `requirements.txt`, delete the environment, and rebuild it from the file. Running the check program before and after should print the same versions. On Windows, use the activation command from the table in [the venv section](#venv).

<details><summary>Full program</summary>

```sh title="rebuild-env"
python3 -m venv .venv
source .venv/bin/activate
python -m pip install numpy pandas scikit-learn jupyterlab
python -m pip freeze > requirements.txt
deactivate
rm -rf .venv
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
```

</details>

The [next chapter](/getting-started-with-python-for-machine-learning-a-beginners-guide) uses this environment for its first programs. If you only want to watch models learn before installing anything, [Nooral](/nooral-the-ml-workbench) runs entirely in the browser.
