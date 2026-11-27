#!/bin/zsh
cd -- "${0:A:h:h}" || exit 1
if curl -fsS http://127.0.0.1:8766/state >/dev/null 2>&1; then
  open http://127.0.0.1:8766
  exit
fi
if command -v uv >/dev/null; then
  exec uv run --no-project --with pyserial python -m scripts.ir_dashboard --wand-only --port 8766 --open
elif [[ -x /opt/homebrew/bin/uv ]]; then
  exec /opt/homebrew/bin/uv run --no-project --with pyserial python -m scripts.ir_dashboard --wand-only --port 8766 --open
fi
exec python3 -m scripts.ir_dashboard --wand-only --port 8766 --open
