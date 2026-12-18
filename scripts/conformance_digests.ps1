# Copyright 2026 Uber Technologies, Inc.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

# Writes the digests group of the conformance suite; the PowerShell
# counterpart of conformance_digests.sh. mkConformance streams the text of
# each digest stream to its standard output, which is handed to Get-FileHash
# as a stream, so the text is never stored. See dev-docs/conformance.md.
#
#   conformance_digests.ps1 <path-to-mkConformance> <out-dir> [max-res] [seed]
param(
    [Parameter(Mandatory = $true)][string]$Generator,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [int]$MaxRes = 6,
    [string]$Seed
)
$ErrorActionPreference = 'Stop'

$streams = 'cells', 'children', 'compact', 'disks', 'distances', 'edges',
    'inspection', 'localIj', 'parents', 'polygons', 'rings', 'roundTrip',
    'vertexes'
$polygonsMaxRes = 2
$patternCounts = 100000, 1000000, 10000000
$sampleMinRes = 8
$sampleMaxRes = 15
$sampleCounts = 10000, 100000, 1000000

$Generator = (Resolve-Path $Generator).Path
$out = Join-Path $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutDir) 'digests'
New-Item -ItemType Directory -Force -Path $out | Out-Null

# Runs the generator and passes its standard output, as bytes, to $Consume.
function Invoke-Generator([string[]]$Arguments, [scriptblock]$Consume) {
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $Generator
    $info.Arguments = $Arguments -join ' '
    $info.RedirectStandardOutput = $true
    $info.UseShellExecute = $false
    $process = [System.Diagnostics.Process]::Start($info)
    $result = & $Consume $process.StandardOutput.BaseStream
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) {
        throw "mkConformance $($info.Arguments) exited with $($process.ExitCode)"
    }
    $result
}

function Get-StreamDigest([string[]]$Arguments) {
    Invoke-Generator $Arguments {
        param($stream)
        (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash.ToLowerInvariant()
    }
}

function Get-StreamLineCount([string[]]$Arguments) {
    Invoke-Generator $Arguments {
        param($stream)
        $buffer = New-Object byte[] 1048576
        $lines = [long]0
        while (($read = $stream.Read($buffer, 0, $buffer.Length)) -gt 0) {
            $text = [System.Text.Encoding]::ASCII.GetString($buffer, 0, $read)
            $lines += $text.Length - $text.Replace("`n", '').Length
        }
        $lines
    }
}

function Write-Rows([string]$Name, [string[]]$Rows) {
    # Record files end every line in a single \n and carry no byte order mark.
    $text = ($Rows -join "`n") + "`n"
    [System.IO.File]::WriteAllText((Join-Path $out $Name), $text,
        (New-Object System.Text.UTF8Encoding $false))
}

$rows = foreach ($res in 0..$MaxRes) {
    $count = Get-StreamLineCount '--digest-text', 'cells', $res
    $digests = foreach ($stream in $streams) {
        if ($stream -eq 'polygons' -and $res -gt $polygonsMaxRes) {
            continue
        }
        $digest = Get-StreamDigest '--digest-text', $stream, $res
        "`"$stream`":`"$digest`""
    }
    "{`"res`":$res,`"count`":$count,`"digests`":{$($digests -join ',')}}"
}
Write-Rows 'resolutions.jsonl' $rows

$rows = foreach ($res in $sampleMinRes..$sampleMaxRes) {
    foreach ($count in $sampleCounts) {
        $digests = foreach ($stream in $streams) {
            if ($stream -eq 'polygons') {
                continue
            }
            $arguments = @()
            if ($Seed) {
                $arguments += '-s', $Seed
            }
            $arguments += '--sample-text', $stream, $res, $count
            $digest = Get-StreamDigest $arguments
            "`"$stream`":`"$digest`""
        }
        "{`"res`":$res,`"count`":$count,`"digests`":{$($digests -join ',')}}"
    }
}
Write-Rows 'samples.jsonl' $rows

$rows = foreach ($count in $patternCounts) {
    $arguments = @()
    if ($Seed) {
        $arguments += '-s', $Seed
    }
    $arguments += '--pattern-text', $count
    $digest = Get-StreamDigest $arguments
    "{`"count`":$count,`"digests`":{`"validity`":`"$digest`"}}"
}
Write-Rows 'patterns.jsonl' $rows
