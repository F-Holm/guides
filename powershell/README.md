# PowerShell

> **Status: planned.** This README lists the dependencies and the planned exercises. The exercises will follow the same layout as the [C guide](../c/README.md), with scripts, modules and Pester tests in each `solution/`.

A guide to PowerShell 7 (`pwsh`, cross-platform): the object pipeline, scripting and advanced functions, modules, error handling, working with structured data, remoting and parallelism, networking and cryptography with .NET, testing with Pester, and debugging.

## Dependencies

| Tool | Used for |
|------|----------|
| PowerShell ≥ 7.4 (`pwsh`) | the shell (Windows PowerShell 5.1 is not enough) |
| Pester ≥ 5 | testing |
| PSScriptAnalyzer | linting |
| VS Code + PowerShell extension (optional) | editing and graphical debugging |
| `openssl` (optional) | cross-checking the crypto exercises |

### Install

**Windows**

```powershell
winget install --id Microsoft.PowerShell --source winget
```

**Debian / Ubuntu / WSL2**

```sh
sudo snap install powershell --classic
# or Microsoft's apt repository: https://learn.microsoft.com/powershell/scripting/install/install-ubuntu
```

**Fedora**

```sh
sudo rpm --import https://packages.microsoft.com/keys/microsoft.asc
curl -sSL https://packages.microsoft.com/config/rhel/9/prod.repo | sudo tee /etc/yum.repos.d/microsoft.repo
sudo dnf install powershell
```

**macOS** (Homebrew)

```sh
brew install --cask powershell
```

**Modules** (all platforms, from the PowerShell Gallery)

```powershell
Install-Module Pester, PSScriptAnalyzer -Scope CurrentUser -Force
```

### Check your setup

```powershell
$PSVersionTable.PSVersion         # 7.x
Get-Module -ListAvailable Pester, PSScriptAnalyzer | Select-Object Name, Version
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | Install and profile | `pwsh`, `$PROFILE`, execution policy, `Get-Help`, `Get-Command` |
| 02 | Cmdlets and the object pipeline | verbs and nouns, objects, `Get-Member`, `Where-Object`, `Select-Object` |
| 03 | Variables and types | .NET types, casting, strings, here-strings, hashtables |
| 04 | Operators and control flow | comparison operators, `-match`, `if`, `switch`, loops |
| 05 | Functions and advanced parameters | `[CmdletBinding()]`, parameter validation, pipeline input |
| 06 | Modules | script modules, manifests, the PowerShell Gallery, `Install-Module` |
| 07 | Error handling | terminating vs non-terminating errors, `try`/`catch`, `$ErrorActionPreference` |
| 08 | Files and providers | `Get-ChildItem`, paths, the registry and other providers |
| 09 | Structured data | JSON, CSV and XML: converting to and from objects |
| 10 | Remoting | PowerShell remoting over SSH, `Invoke-Command`, sessions |
| 11 | Jobs and parallelism | background jobs, thread jobs, `ForEach-Object -Parallel` |
| 12 | Debugging | `Set-PSBreakpoint`, `Wait-Debugger`, `Set-PSDebug -Trace`, `Write-Debug` |
| 13 | Sockets with .NET | `TcpListener`, `TcpClient`, streams |
| 14 | HTTP | `Invoke-RestMethod`, `Invoke-WebRequest`, a simple `HttpListener` server |
| 15 | Cryptography with .NET | `System.Security.Cryptography`: SHA-256, HMAC, AES-GCM, certificates |
| 16 | Testing with Pester | `Describe`/`It`, mocks, code coverage |
| 17 | Linting | PSScriptAnalyzer rules and settings |
| 18 | Capstone | a tested administration module with encrypted configuration |
