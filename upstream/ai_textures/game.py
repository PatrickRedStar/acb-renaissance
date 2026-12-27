"""Выбор игры: AC=acb (Brotherhood) или AC=acr (Revelations, по умолчанию)."""
import os
AC = os.environ.get("AC", "acr")
G = os.path.expanduser("~/.local/share/Steam/steamapps/common/") + {"acr": "Assassin's Creed Revelations/", "acb": "Assassins Creed Brotherhood/"}[AC]
IDX = {"acr": "ai_textures/index.pkl", "acb": "ai_textures/index_acb.pkl"}[AC]
W = {"acr": "ai_textures/work", "acb": "ai_textures/work_acb"}[AC]
