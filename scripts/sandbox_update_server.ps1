<#
.SYNOPSIS
    Inside Windows Sandbox only: stands in for tapcorrect.com, so the update
    test (sandbox_inside.ps1 -UpdateFiles) runs the real update path without
    publishing anything.

.DESCRIPTION
    Serves the files in -Root over HTTPS on port 443 by their name, whatever
    folder the request names (update.txt, the installer it points to).
    sandbox_inside.ps1 points tapcorrect.com at 127.0.0.1 in this Windows'
    hosts file and trusts a certificate made for it here. The manifest is
    signed on the host with the release key: the tray and the update task
    check it exactly as they check a real one. Logs every request to -Log.
#>
param([Parameter(Mandatory)][string]$Root, [Parameter(Mandatory)][string]$Log)
$ErrorActionPreference = "Stop"
$listener = New-Object System.Net.HttpListener
$listener.Prefixes.Add("https://+:443/")
$listener.Start()
Add-Content -Path $Log -Value "$(Get-Date -Format HH:mm:ss) listening"
while ($listener.IsListening) {
    $context = $listener.GetContext()
    $name = [IO.Path]::GetFileName($context.Request.Url.AbsolutePath)
    $path = Join-Path $Root $name
    $status = 404
    if ($name -and (Test-Path -LiteralPath $path -PathType Leaf)) {
        $bytes = [IO.File]::ReadAllBytes($path)
        $context.Response.ContentLength64 = $bytes.Length
        $context.Response.OutputStream.Write($bytes, 0, $bytes.Length)
        $status = 200
    }
    else { $context.Response.StatusCode = 404 }
    $context.Response.Close()
    Add-Content -Path $Log -Value "$(Get-Date -Format HH:mm:ss) $status $($context.Request.Url.AbsolutePath)"
}
