#!/bin/bash
# PortWars: Conquest - inicializacao pelo PortMaster (ArkOS, dArkOS, ROCKNIX, AmberELEC...)

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/portwarsconquest"
CONFDIR="$GAMEDIR/conf"
mkdir -p "$CONFDIR"
cd "$GAMEDIR"

> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

if [ "${DEVICE_ARCH:-aarch64}" != "aarch64" ]; then
  echo "Aviso: este pacote foi compilado para aarch64 (aparelho: $DEVICE_ARCH)"
fi

# bibliotecas extras opcionais (se o firmware nao tiver SDL2_image/SDL2_mixer)
export LD_LIBRARY_PATH="$GAMEDIR/libs.${DEVICE_ARCH:-aarch64}:$GAMEDIR/libs:$LD_LIBRARY_PATH"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export PORTWARS_DATA="$GAMEDIR"
export PORTWARS_SAVE="$CONFDIR"
export PORTWARS_FULLSCREEN=1

chmod +x "$GAMEDIR/portwarsconquest"

# gptokeyb apenas para o atalho de saida (o jogo le o controle direto pelo SDL)
$GPTOKEYB "portwarsconquest" &
if command -v pm_platform_helper > /dev/null 2>&1; then
  pm_platform_helper "$GAMEDIR/portwarsconquest"
fi

./portwarsconquest

if command -v pm_finish > /dev/null 2>&1; then
  pm_finish
else
  $ESUDO kill -9 $(pidof gptokeyb) 2> /dev/null
  $ESUDO systemctl restart oga_events &
  printf "\033c" > /dev/tty0
fi
