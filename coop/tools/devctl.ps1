# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Sends commands to one player's copy of the game through the plugin's local control channel.
#   .\devctl.ps1 1 status pos             # player 1
#   .\devctl.ps1 2 "console tgm" "pad"    # player 2
$ErrorActionPreference = 'Stop'
$player = [int]$args[0]
$commands = @($args | Select-Object -Skip 1)
if ($player -lt 1 -or $commands.Count -eq 0) { throw 'Usage: devctl.ps1 <player> <command> [<command> ...]' }
$tokenPath = Join-Path ([Environment]::GetFolderPath('MyDocuments')) "My Games\Fallout4\F4SE\F4Multiplayer_p${player}_dev.token"
$token = (Get-Content $tokenPath -Raw).Trim()
$client = New-Object System.Net.Sockets.TcpClient
$client.Connect('127.0.0.1', 7790 + $player)
try {
    $stream = $client.GetStream(); $stream.ReadTimeout = 15000
    $writer = New-Object System.IO.StreamWriter($stream); $writer.NewLine = "`n"; $writer.AutoFlush = $true
    $reader = New-Object System.IO.StreamReader($stream)
    $writer.WriteLine("auth $token")
    if ($reader.ReadLine() -ne 'ok') { throw 'Authentication failed' }
    foreach ($command in $commands) { $writer.WriteLine($command); "[p$player] > $command"; $reader.ReadLine() }
}
finally { $client.Close() }
