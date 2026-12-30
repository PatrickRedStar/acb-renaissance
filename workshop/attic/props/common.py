"""Shared archive DataPC.forge -> own cache (read only for the game)."""
import sys,pickle;from pathlib import Path;sys.path.insert(0,'../../archives');import extract
extract.HERE=Path('.').resolve();extract.index('DataPC')
