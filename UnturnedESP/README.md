# UnturnedESP

ESP externo para Unturned (Unity 2022.3.62f3 / Mono) com **toda leitura em kernel** através de um driver assinado fora da LOLDrivers. O processo do jogo não é aberto com `OpenProcess`, não é injetado e não recebe patch: o user-mode só manda pedidos ao driver e desenha um overlay GDI por cima da janela do jogo.

## Backend de memória

| item | valor |
|---|---|
| driver | `driver\l1malwarebits.sys` (l1malwarebits_sys, KPRL TECNOLOGIA LTDA) |
| sha256 | `E15BF768353C1F4CE182B4C8C211C712F6D310170166222BDE051DFADFC14AAD` |
| device | `\Device\KPRL` / `\DosDevices\KPRL` (`\\.\KPRL`) |
| IOCTL leitura | `0x234408` (METHOD_BUFFERED, struct de 0x70 bytes) |
| carga | SCM: copia o `.sys` para `System32\drivers\<service>.sys`, cria serviço `SERVICE_KERNEL_DRIVER` e dá `StartService`; ao sair para/remove o serviço e apaga o arquivo |

IOCTLs confirmadas por disassembly do `l1malwarebits.sys`:

| IOCTL | handler | função | campos do request (SystemBuffer) |
|---|---|---|---|
| `0x234408` | `0x185B` | `MmCopyVirtualMemory(alvo, src, atual, dst, size, KernelMode)` | `[+0x08]=dst` (VA nosso), `[+0x10]=src` (VA no alvo), `[+0x18]=size (u32)`, `[+0x20]=pid (u32)` |
| `0x23D584` | `0x17CB` | `PsGetProcessPeb(pid)` | `[+0x00]=pid` → resposta em `[+0x30]` (PEB) |
| `0x23CC0C` | `0x17F8` | `PsGetProcessSectionBaseAddress(pid)` | `[+0x00]=pid` → resposta em `[+0x08]` (base do exe) |
| `0x239584` | `0x1818` | CR3 do processo | `[+0x00]=pid` → resposta em `[+0x38]` |
| `0x229584` | `0x1707` | `PsLookupProcessByProcessId(pid)` | `[+0x00]=pid` → resposta em `[+0x40]` (EPROCESS) |
| `0x234404` | `0x18B2` | leitura física por page-table walk | — (não usada) |

O request de leitura é montado em `src/kprl.cpp` (`KprlRequest`, `static_assert` de 0x70). O `DeviceIoControl` vai sem output buffer: o driver escreve o resultado direto no nosso VA via `MmCopyVirtualMemory` e só seta `IoStatus.Information = 0x70`.

Nada no user-mode chama `ReadProcessMemory`/`WriteProcessMemory` no jogo. A base do `mono-2.0-bdwgc.dll` e do `Unturned.exe` é obtida andando o `PEB->Ldr->InMemoryOrderModuleList` do alvo **pelo próprio driver** (IOCTL `0x23D584` + leituras), sem handle no processo do jogo. Toolhelp fica só como fallback.

## Resolvedor Mono (runtime)

Offsets confirmados por disassembly do `mono-2.0-bdwgc.dll` atual e da metadata do `Assembly-CSharp.dll`:

- `mono_get_root_domain` RVA `0xA71B0` → slot global em RVA `0x751020` (lido dinamicamente pelo export; fallback fixo).
- `MonoDomain+0x94` = domain_id, `+0xA0` = GSList de assemblies (`asm+0x10` nome, `asm+0x60` image).
- `MonoImage+0x4D0` = class cache (hash table inline: `+0x18` size, `+0x20` buckets; nó = `MonoClass`, key TypeDef token em `+0x58`, next em `+0x108`).
- `MonoClass`: name `+0x48`, namespace `+0x50`, vtable_size `+0x5C`, fields `+0x98` (stride 0x20), runtime_info `+0xD0`, num_fields `+0x100`.
- `MonoClassField`: name `+0x8`, offset `+0x18`.
- vtable = `[[klass+0xD0] + 8 + 8*domain_id]`; static data = `[vtable+0x48+8*vtable_size]` quando `dword [vtable+0x30] & 4`.

Classes/fields usados (nomes exatos do build atual, resolvidos em runtime por nome — nada hardcoded de offset de campo):

- `SDG.Unturned.Provider._clients` (`List<SteamPlayer>`: `_items` `+0x10`, `_size` `+0x18`, elementos em `array+0x20`).
- `SDG.Unturned.SteamPlayer`: `_player`, `_playerID`, `_isAdmin`.
- `SDG.Unturned.SteamPlayerID`: `_characterName`, `_playerName`.
- `SDG.Unturned.Player`: `_life`, `_look`, `_character`, `_first`, static `_localPlayer`.
- `SDG.Unturned.PlayerLife`: `_isDead`, `_health`.
- `SDG.Unturned.PlayerLook`: `_characterCamera`, `mainCameraTargetFieldOfView`.
- `SDG.Unturned.ZombieManager._regions` → `ZombieRegion._zombies` → `Zombie` (`skeleton`, `eyes`, `isDead`, `health`, `maxHealth`, `interpPositionTarget`).

Posição/rotação: `Transform` gerenciado → `m_CachedPtr` (`+0x10`) → `TransformAccess` (`+0x38`: hierarchy, index) → `localTransforms` (`hierarchy+0x18`, TRS de 0x30) + `parentIndices` (`hierarchy+0x20`), subindo a árvore de pais. Câmera: `PlayerLook._characterCamera` → nativo `+0x30` (GameObject) → `+0x30` (componentes) → `+0x8` (Transform). Fallback: `Player._first`; FOV automático por `mainCameraTargetFieldOfView` (fallback 90).

## Build

```
build.bat
```

Usa `D:\msbuild\VC\Auxiliary\Build\vcvars64.bat` + `cl` (`/std:c++20 /O2`), compila o ImGui de `third_party\imgui` junto e linka `d3d11.lib dxgi.lib d3dcompiler.lib dcomp.lib`. Gera `UnturnedESP.exe` na raiz desta pasta. O zip original do ImGui está em `third_party\imgui-1.91.8.zip` (SHA256 `C17AA6AB...686B98`).

## Uso

1. Build como admin (ou terminal elevado).
2. `UnturnedESP.exe` — espera o `Unturned.exe`, carrega o driver, resolve o Mono e abre o overlay. Log em `unturned_esp.log`.
3. Entre num mapa. O overlay (ImGui + D3D11 + DirectComposition) segue a área cliente da janela do Unturned e some quando o jogo não está em foco (ajuste `hide_unfocused=0` para manter sempre).
4. `F8` liga/desliga o ESP. `Insert` abre/fecha o menu (ver abaixo).
5. Ao sair pelo console/`taskkill` o serviço é parado; se algo travar, rode `UnturnedESP.exe --uninstall` como admin para remover serviço e `.sys`.

## Interface (menu)

O menu é renderizado com **ImGui 1.91.8** (`third_party/imgui`, MIT) sobre **D3D11 + DirectComposition**: swapchain de composição com alpha premultiplicado e janela `WS_EX_NOREDIRECTIONBITMAP`, ou seja, transparência por pixel (sem color key) e fonte com antialiasing.

- `Insert` abre/fecha o menu. Ao abrir, o overlay vira a janela ativa (o cursor do jogo é liberado); ao fechar, o foco volta pro Unturned.
- `F8` liga/desliga o ESP a qualquer momento, com o menu aberto ou fechado.
- Com o menu fechado o overlay é click-through (`WS_EX_TRANSPARENT | WS_EX_NOACTIVATE`), o jogo recebe mouse/teclado normal.
- Com o menu aberto, os cliques vão pro menu (o jogo não recebe input enquanto o menu está aberto).
- Controles: checkboxes de Jogadores, Zumbis, Nomes, Vida, Distancia, Snapline, Esconder sem foco; sliders de Distancia maxima (50-1500 m) e FOV (0 = auto). Toda alteração grava `unturned_esp.ini` na hora.
- `font_size` continua só no `.ini` (a fonte é carregada na criação do overlay).

O menu depende de DWM/DirectComposition (padrão no Windows 10/11). Se a criação falhar, o log mostra `overlay erro: ...` e o app continua rodando sem overlay (`--diag` segue funcionando).

Modo diagnóstico (console, sem overlay, dump a cada 2s de câmera, players e zumbis):

```
UnturnedESP.exe --diag
```

Flags: `--diag`, `--uninstall`, `--keep` (não remove serviço/arquivo ao sair), `--service=NOME`, `--fov=90`, `--driver=CAMINHO`.

Para usar em fullscreen real (exclusivo), troque para **Janela** ou **Borderless** nas opções do Unturned — overlay em camada não aparece por cima de swapchain exclusiva.

## Config (`unturned_esp.ini`)

| chave | default | efeito |
|---|---|---|
| `show_players` | `1` | caixas/nome/distância de jogadores |
| `show_zombies` | `1` | caixas de zumbis |
| `show_names` | `1` | nome do jogador acima da caixa |
| `show_health` | `1` | barra de vida na lateral |
| `show_distance` | `1` | distância em metros |
| `show_snapline` | `0` | linha do centro da tela até o alvo |
| `max_distance` | `600` | corte por distância (m) |
| `fov_override` | `0` | 0 = auto (FOV do jogo); senão usa o valor |
| `font_size` | `14` | tamanho da fonte |
| `hide_unfocused` | `1` | esconde o ESP quando o Unturned não é a janela ativa (o menu aberto ignora) |
| `toggle_key` | `F8` | tecla de toggle do ESP (`F1`-`F12`, `INSERT`, `DELETE`, `HOME`, `END`, `PAUSE`, VK numérico); o menu é sempre `Insert` |
| `service_name` | `KprlMem` | nome do serviço criado no SCM |
| `keep_installed` | `0` | 1 = deixa driver/serviço instalados ao sair |
| `driver_path` | `driver\l1malwarebits.sys` | relativo à pasta do exe |

## Limites conhecidos

- Precisa de admin para carregar o driver (SCM). Sem admin o log mostra `OpenSCManager failed` e o processo encerra.
- Se o driver for rejeitado no carregamento (blocklist do Windows/BattlEye), o log mostra o erro do `StartService`/`CreateFile`; `--keep` + `--uninstall` limpam o serviço.
- O box usa `_first` como topo e `_character` como base, com clamp de altura; se o build mudar o significado desses transforms o box sai deslocado mas ainda cai no fallback de altura fixa.
- Zombies dependem de `ZombieManager._regions`; se a classe mudar de layout, `--diag` mostra `zombies=0` e o resto continua funcionando.
