/* Every text the user sees, in every language. One row per text:
 *   X(name, 简体中文, 繁體中文, English, 日本語, 한국어, Français, Deutsch, Español)
 * Included several times with different X (lang.h: the numbers S_<name>; lang.c: the
 * texts; lang.inc: the numbers for the assembly). Each program has its own rows:
 * SnapRail.com (CONSOLE), the installer (SETUP), SnapRail.exe (neither).
 * A row's texts take the same % arguments in the same order. */

#if defined(CONSOLE)

X(HELP,
  "：又快又轻的截图工具\n"
  "\n"
  "  SnapRail                     启动（已启动就看状态）\n"
  "  SnapRail capture             开始截图，和按 F1 一样\n"
  "  SnapRail capture --full --out a.png        整个屏幕存成文件\n"
  "  SnapRail capture --rect 0,0,800,600        截这块区域到剪贴板\n"
  "  SnapRail pin [图片]          贴到屏幕，不给图片就贴剪贴板\n"
  "  SnapRail ocr                 框选一块区域识别文字，加 --copy 直接复制\n"
  "  SnapRail settings            打开首选项\n"
  "  SnapRail update              检查更新，--install 安装新版（便携版打开下载页）\n"
  "  SnapRail status              看状态\n"
  "  SnapRail quit                退出\n"
  "\n"
  "小提示：\n"
  "  capture 还能加 --clip（复制）、--pin（贴图），可以一起用\n"
  "  start 可以临时换热键：--hotkey Ctrl+Alt+A（另有 --pin-hotkey、--toggle-hotkey）\n"
  "  start --gdi 用省内存的截屏方式，--dxgi 换回最快的\n"
  "  任何命令加 --json，输出给程序读\n"
  "\n"
  "退出码：0 成功，1 失败，2 参数不对，3 没在运行，4 没东西可贴，5 热键被占用\n",

  "：又快又輕的截圖工具\n"
  "\n"
  "  SnapRail                     啟動（已啟動就看狀態）\n"
  "  SnapRail capture             開始截圖，和按 F1 一樣\n"
  "  SnapRail capture --full --out a.png        整個螢幕存成檔案\n"
  "  SnapRail capture --rect 0,0,800,600        截這塊區域到剪貼簿\n"
  "  SnapRail pin [圖片]          貼到螢幕，不給圖片就貼剪貼簿\n"
  "  SnapRail ocr                 框選一塊區域辨識文字，加 --copy 直接複製\n"
  "  SnapRail settings            開啟偏好設定\n"
  "  SnapRail update              檢查更新，--install 安裝新版（便攜版開啟下載頁）\n"
  "  SnapRail status              看狀態\n"
  "  SnapRail quit                結束\n"
  "\n"
  "小提示：\n"
  "  capture 還能加 --clip（複製）、--pin（貼圖），可以一起用\n"
  "  start 可以臨時換快速鍵：--hotkey Ctrl+Alt+A（另有 --pin-hotkey、--toggle-hotkey）\n"
  "  start --gdi 用省記憶體的截圖方式，--dxgi 換回最快的\n"
  "  任何指令加 --json，輸出給程式讀\n"
  "\n"
  "結束代碼：0 成功，1 失敗，2 參數不對，3 沒在執行，4 沒東西可貼，5 快速鍵被佔用\n",

  ": fast, light screenshots\n"
  "\n"
  "  SnapRail                     start (shows the status if already running)\n"
  "  SnapRail capture             start a capture, like pressing F1\n"
  "  SnapRail capture --full --out a.png        save the whole screen to a file\n"
  "  SnapRail capture --rect 0,0,800,600        copy that area to the clipboard\n"
  "  SnapRail pin [image]         pin an image, or the clipboard without one\n"
  "  SnapRail ocr                 select an area and read its text; --copy copies it at once\n"
  "  SnapRail settings            open Settings\n"
  "  SnapRail update              check for updates; --install installs it (portable builds open the release page)\n"
  "  SnapRail status              show the status\n"
  "  SnapRail quit                quit\n"
  "\n"
  "Tips:\n"
  "  capture also takes --clip (copy) and --pin (pin), together if you like\n"
  "  start can set hotkeys for this run: --hotkey Ctrl+Alt+A (also --pin-hotkey, --toggle-hotkey)\n"
  "  start --gdi uses the low-memory capture mode, --dxgi goes back to the fastest\n"
  "  add --json to any command for output a program can read\n"
  "\n"
  "Exit codes: 0 ok, 1 failed, 2 bad arguments, 3 not running, 4 nothing to pin, 5 hotkey in use\n",

  "：軽くて速いスクリーンショットツール\n"
  "\n"
  "  SnapRail                     起動（起動済みなら状態を表示）\n"
  "  SnapRail capture             キャプチャ開始（F1 と同じ）\n"
  "  SnapRail capture --full --out a.png        画面全体をファイルに保存\n"
  "  SnapRail capture --rect 0,0,800,600        この範囲をクリップボードにコピー\n"
  "  SnapRail pin [画像]          画像をピン留め（省略時はクリップボード）\n"
  "  SnapRail ocr                 範囲を選んで文字を読み取る。--copy でそのままコピー\n"
  "  SnapRail settings            設定を開く\n"
  "  SnapRail update              更新を確認（--install でインストール、ポータブル版はリリースページを開く）\n"
  "  SnapRail status              状態を表示\n"
  "  SnapRail quit                終了\n"
  "\n"
  "ヒント：\n"
  "  capture には --clip（コピー）と --pin（ピン留め）も付けられます（併用可）\n"
  "  start でホットキーを一時変更：--hotkey Ctrl+Alt+A（--pin-hotkey、--toggle-hotkey も）\n"
  "  start --gdi は省メモリ方式、--dxgi で最速の方式に戻します\n"
  "  どのコマンドも --json でプログラム向けの出力になります\n"
  "\n"
  "終了コード：0 成功、1 失敗、2 引数エラー、3 未起動、4 ピン留め対象なし、5 ホットキー使用中\n",

  ": 가볍고 빠른 화면 캡처 도구\n"
  "\n"
  "  SnapRail                     시작 (실행 중이면 상태 표시)\n"
  "  SnapRail capture             캡처 시작 (F1과 같음)\n"
  "  SnapRail capture --full --out a.png        전체 화면을 파일로 저장\n"
  "  SnapRail capture --rect 0,0,800,600        이 영역을 클립보드에 복사\n"
  "  SnapRail pin [이미지]        화면에 고정 (이미지가 없으면 클립보드)\n"
  "  SnapRail ocr                 영역을 선택해 텍스트 인식, --copy 는 바로 복사\n"
  "  SnapRail settings            설정 열기\n"
  "  SnapRail update              업데이트 확인 (--install로 설치, 포터블 버전은 릴리스 페이지 열기)\n"
  "  SnapRail status              상태 표시\n"
  "  SnapRail quit                종료\n"
  "\n"
  "팁:\n"
  "  capture에 --clip(복사), --pin(고정)을 함께 쓸 수 있습니다\n"
  "  start로 단축키를 임시 변경: --hotkey Ctrl+Alt+A (--pin-hotkey, --toggle-hotkey도 가능)\n"
  "  start --gdi는 메모리 절약 방식을 쓰고, --dxgi는 가장 빠른 방식으로 되돌립니다\n"
  "  어떤 명령이든 --json을 붙이면 프로그램용 출력이 됩니다\n"
  "\n"
  "종료 코드: 0 성공, 1 실패, 2 잘못된 인수, 3 실행 중 아님, 4 고정할 것 없음, 5 단축키 사용 중\n",

  " : des captures d'écran rapides et légères\n"
  "\n"
  "  SnapRail                     démarrer (ou afficher l'état si déjà lancé)\n"
  "  SnapRail capture             lancer une capture, comme avec F1\n"
  "  SnapRail capture --full --out a.png        enregistrer tout l'écran dans un fichier\n"
  "  SnapRail capture --rect 0,0,800,600        copier cette zone dans le presse-papiers\n"
  "  SnapRail pin [image]         épingler une image, sinon le presse-papiers\n"
  "  SnapRail ocr                 sélectionner une zone et lire son texte ; --copy le copie aussitôt\n"
  "  SnapRail settings            ouvrir les préférences\n"
  "  SnapRail update              chercher une mise à jour ; --install l'installe (portable : page de publication)\n"
  "  SnapRail status              afficher l'état\n"
  "  SnapRail quit                quitter\n"
  "\n"
  "Astuces :\n"
  "  capture accepte aussi --clip (copier) et --pin (épingler), ensemble si besoin\n"
  "  start peut changer les raccourcis pour cette fois : --hotkey Ctrl+Alt+A (aussi --pin-hotkey, --toggle-hotkey)\n"
  "  start --gdi choisit la capture économe en mémoire, --dxgi revient à la plus rapide\n"
  "  ajoutez --json à une commande pour une sortie lisible par un programme\n"
  "\n"
  "Codes de sortie : 0 succès, 1 échec, 2 arguments invalides, 3 non lancé, 4 rien à épingler, 5 raccourci déjà pris\n",

  ": schnelles, schlankes Screenshot-Tool\n"
  "\n"
  "  SnapRail                     starten (zeigt den Status, wenn es schon läuft)\n"
  "  SnapRail capture             Aufnahme starten, wie mit F1\n"
  "  SnapRail capture --full --out a.png        ganzen Bildschirm in eine Datei speichern\n"
  "  SnapRail capture --rect 0,0,800,600        diesen Bereich in die Zwischenablage kopieren\n"
  "  SnapRail pin [Bild]          Bild anheften, ohne Bild die Zwischenablage\n"
  "  SnapRail ocr                 Bereich wählen und Text erkennen; --copy kopiert ihn sofort\n"
  "  SnapRail settings            Einstellungen öffnen\n"
  "  SnapRail update              nach Updates suchen; --install installiert sie (portable Versionen öffnen die Release-Seite)\n"
  "  SnapRail status              Status anzeigen\n"
  "  SnapRail quit                beenden\n"
  "\n"
  "Tipps:\n"
  "  capture kennt auch --clip (kopieren) und --pin (anheften), auch zusammen\n"
  "  start kann Tastenkürzel für diesen Lauf setzen: --hotkey Ctrl+Alt+A (auch --pin-hotkey, --toggle-hotkey)\n"
  "  start --gdi nimmt den sparsamen Aufnahmemodus, --dxgi wieder den schnellsten\n"
  "  mit --json liefert jeder Befehl eine Ausgabe für Programme\n"
  "\n"
  "Exitcodes: 0 ok, 1 Fehler, 2 falsche Argumente, 3 läuft nicht, 4 nichts zum Anheften, 5 Tastenkürzel belegt\n",

  ": capturas de pantalla rápidas y ligeras\n"
  "\n"
  "  SnapRail                     iniciar (o ver el estado si ya está en ejecución)\n"
  "  SnapRail capture             iniciar una captura, como con F1\n"
  "  SnapRail capture --full --out a.png        guardar toda la pantalla en un archivo\n"
  "  SnapRail capture --rect 0,0,800,600        copiar esa zona al portapapeles\n"
  "  SnapRail pin [imagen]        fijar una imagen o, sin ella, el portapapeles\n"
  "  SnapRail ocr                 seleccionar una zona y leer su texto; --copy lo copia al momento\n"
  "  SnapRail settings            abrir los ajustes\n"
  "  SnapRail update              buscar actualizaciones; --install la instala (portable abre la página de publicación)\n"
  "  SnapRail status              ver el estado\n"
  "  SnapRail quit                salir\n"
  "\n"
  "Consejos:\n"
  "  capture también admite --clip (copiar) y --pin (fijar), juntos si quieres\n"
  "  start puede cambiar los atajos para esta vez: --hotkey Ctrl+Alt+A (también --pin-hotkey, --toggle-hotkey)\n"
  "  start --gdi usa el modo ligero, --dxgi vuelve al rápido\n"
  "  añade --json a cualquier comando para una salida legible por programas\n"
  "\n"
  "Códigos de salida: 0 correcto, 1 error, 2 argumentos incorrectos, 3 no iniciado, 4 nada que fijar, 5 atajo en uso\n")

X(NO_EXE,
  "找不到 SnapRail.exe。请将主程序和命令行启动器放在同一文件夹中\n",
  "找不到 SnapRail.exe。請將主程式和命令列啟動器放在同一資料夾中\n",
  "SnapRail.exe not found. Put it and the command-line launcher in the same folder\n",
  "SnapRail.exe が見つかりません。コマンドラインランチャーと同じフォルダーに置いてください\n",
  "SnapRail.exe를 찾을 수 없습니다. 명령줄 실행 파일과 같은 폴더에 두세요\n",
  "SnapRail.exe introuvable. Placez-le dans le même dossier que le lanceur de commandes\n",
  "SnapRail.exe nicht gefunden. Legen Sie es in denselben Ordner wie den Befehlszeilenstarter\n",
  "No se encuentra SnapRail.exe. Colócalo en la misma carpeta que el iniciador de comandos\n")
X(CANNOT_START,
  "无法启动 SnapRail.exe\n", "無法啟動 SnapRail.exe\n", "Cannot start SnapRail.exe\n",
  "SnapRail.exe を起動できません\n", "SnapRail.exe를 시작할 수 없습니다\n",
  "Impossible de lancer SnapRail.exe\n", "SnapRail.exe lässt sich nicht starten\n",
  "No se puede iniciar SnapRail.exe\n")
X(START_FAILED,
  "SnapRail.exe 没有正常启动\n", "SnapRail.exe 沒有正常啟動\n", "SnapRail.exe did not start properly\n",
  "SnapRail.exe が正常に起動しませんでした\n", "SnapRail.exe가 제대로 시작되지 않았습니다\n",
  "SnapRail.exe n'a pas démarré correctement\n", "SnapRail.exe ist nicht richtig gestartet\n",
  "SnapRail.exe no se inició correctamente\n")
X(UPD_USAGE,
  "用法：SnapRail update [--install] [--json]\n", "用法：SnapRail update [--install] [--json]\n",
  "Usage: SnapRail update [--install] [--json]\n", "使い方：SnapRail update [--install] [--json]\n",
  "사용법: SnapRail update [--install] [--json]\n", "Usage : SnapRail update [--install] [--json]\n",
  "Aufruf: SnapRail update [--install] [--json]\n", "Uso: SnapRail update [--install] [--json]\n")
X(DOWNLOADING,
  "正在下载新版本...\n", "正在下載新版本...\n", "Downloading the new version...\n",
  "新バージョンをダウンロード中...\n", "새 버전 다운로드 중...\n",
  "Téléchargement de la nouvelle version...\n", "Neue Version wird heruntergeladen...\n",
  "Descargando la nueva versión...\n")
X(UPDATED,
  "已更新到 %s\n", "已更新到 %s\n", "Updated to %s\n", "%s に更新しました\n", "업데이트 완료: %s\n",
  "Mis à jour vers %s\n", "Auf %s aktualisiert\n", "Actualizado a %s\n")
X(NET_FAILED,
  "检查失败，请检查网络\n", "檢查失敗，請確認網路\n", "Check failed. Is the network up?\n",
  "確認に失敗しました。ネットワークを確認してください\n", "확인 실패. 네트워크를 확인하세요\n",
  "Échec de la recherche. Vérifiez le réseau\n", "Suche fehlgeschlagen. Netzwerk prüfen\n",
  "Error al buscar. Revisa la conexión\n")
X(UPD_FAILED,
  "更新失败，请稍后再试\n", "更新失敗，請稍後再試\n", "Update failed. Try again later\n",
  "更新に失敗しました。後でもう一度お試しください\n", "업데이트 실패. 나중에 다시 시도하세요\n",
  "Échec de la mise à jour. Réessayez plus tard\n", "Update fehlgeschlagen. Später erneut versuchen\n",
  "Error al actualizar. Inténtalo más tarde\n")
X(PORTABLE_NEWER,
  "有新版本 %s（现在是 %s）。运行 SnapRail update --install 可在本地更新：%s\n", "有新版本 %s（目前是 %s）。运行 SnapRail update --install 可在本地更新：%s\n",
  "New version %s (this is %s). Run SnapRail update --install to update locally: %s\n",
  "新バージョン %s があります（現在は %s）。SnapRail update --install でローカル更新できます：%s\n",
  "새 버전 %s (현재 %s). SnapRail update --install로 로컬 업데이트: %s\n",
  "Nouvelle version %s (actuelle : %s). Exécutez SnapRail update --install pour mettre à jour localement : %s\n",
  "Neue Version %s (installiert: %s). Mit SnapRail update --install lokal aktualisieren: %s\n",
  "Nueva versión %s (actual: %s). Ejecuta SnapRail update --install para actualizar localmente: %s\n")
X(NEWER,
  "有新版本 %s（现在是 %s），运行 SnapRail update --install 安装\n",
  "有新版本 %s（現在是 %s），執行 SnapRail update --install 安裝\n",
  "New version %s (this is %s). Run SnapRail update --install to install it\n",
  "新バージョン %s があります（現在は %s）。SnapRail update --install でインストールできます\n",
  "새 버전 %s (현재 %s). SnapRail update --install로 설치하세요\n",
  "Nouvelle version %s (actuelle : %s). Lancez SnapRail update --install pour l'installer\n",
  "Neue Version %s (installiert: %s). Mit SnapRail update --install installieren\n",
  "Nueva versión %s (actual: %s). Ejecuta SnapRail update --install para instalarla\n")
X(NO_RELEASE,
  "还没有发布的版本\n", "還沒有發布的版本\n", "No release yet\n", "まだリリースがありません\n",
  "아직 공개된 버전이 없습니다\n", "Aucune version publiée\n", "Noch keine Version veröffentlicht\n",
  "Aún no hay versiones\n")
X(LATEST,
  "已是最新版本 %s\n", "已是最新版本 %s\n", "%s is the latest version\n", "%s は最新バージョンです\n",
  "최신 버전입니다 (%s)\n", "%s est la dernière version\n", "%s ist die neueste Version\n",
  "%s es la última versión\n")
X(NOT_RUNNING,
  "SnapRail 没有在运行\n", "SnapRail 沒有在執行\n", "SnapRail is not running\n",
  "SnapRail は起動していません\n", "SnapRail가 실행 중이 아닙니다\n", "SnapRail n'est pas lancé\n",
  "SnapRail läuft nicht\n", "SnapRail no está en ejecución\n")
X(GONE,
  "SnapRail 在截图结束前退出了\n", "SnapRail 在截圖結束前結束了\n", "SnapRail quit before the capture ended\n",
  "キャプチャの終了前に SnapRail が終了しました\n", "캡처가 끝나기 전에 SnapRail가 종료되었습니다\n",
  "SnapRail s'est fermé avant la fin de la capture\n", "SnapRail wurde vor dem Ende der Aufnahme beendet\n",
  "SnapRail se cerró antes de terminar la captura\n")
X(NO_CONNECT,
  "无法连接 SnapRail 后台进程\n", "無法連線到 SnapRail 背景處理程序\n",
  "Cannot reach the SnapRail background process\n", "SnapRail のバックグラウンドプロセスに接続できません\n",
  "SnapRail 백그라운드 프로세스에 연결할 수 없습니다\n",
  "Impossible de joindre le processus d'arrière-plan de SnapRail\n",
  "Der Hintergrundprozess von SnapRail ist nicht erreichbar\n",
  "No se puede conectar con el proceso en segundo plano de SnapRail\n")

#elif defined(SETUP)

X(FONT, "Microsoft YaHei UI", "Microsoft JhengHei UI", "Segoe UI", "Yu Gothic UI", "Malgun Gothic", "Segoe UI",
  "Segoe UI", "Segoe UI")
X(S_CAPTION,
  "安装 SnapRail", "安裝 SnapRail", "Install SnapRail", "SnapRail のインストール", "SnapRail 설치",
  "Installer SnapRail", "SnapRail installieren", "Instalar SnapRail")
X(S_SUB,
  "极度轻量的快速截图贴图工具", "極度輕量的快速截圖貼圖工具", "A tiny, fast screenshot and pin tool",
  "超軽量で高速なスクリーンショット＆ピン留めツール", "아주 가볍고 빠른 화면 캡처, 고정 도구",
  "Captures et épingles, ultralégères et rapides", "Winzig und schnell: Screenshots und Pins",
  "Capturar y fijar, rápido y ultraligero")
X(S_BOOTSTRAP_CONFIRM,
  "此引导程序会下载完整安装包后继续。要继续吗？", "此引導程式會下載完整安裝程式後繼續。要繼續嗎？",
  "This bootstrap downloads the full installer before continuing. Continue?",
  "この引き継ぎプログラムは完全なインストーラーをダウンロードします。続行しますか？",
  "이 부트스트랩은 전체 설치 프로그램을 다운로드한 뒤 계속합니다. 계속할까요?",
  "Ce lanceur téléchargera l’installateur complet avant de continuer. Continuer ?",
  "Dieses Startprogramm lädt zuerst das vollständige Installationsprogramm herunter. Fortfahren?",
  "Este iniciador descargará el instalador completo antes de continuar. ¿Continuar?")
X(S_BOOTSTRAP_DOWNLOAD,
  "正在下载完整安装包，请稍候…", "正在下載完整安裝程式，請稍候…", "Downloading the full installer…",
  "完全なインストーラーをダウンロード中…", "전체 설치 프로그램 다운로드 중…", "Téléchargement de l’installateur complet…",
  "Vollständiges Installationsprogramm wird heruntergeladen…", "Descargando el instalador completo…")
X(S_BOOTSTRAP_FAILED,
  "无法下载或启动完整安装包。请检查网络连接后重试。", "無法下載或啟動完整安裝程式。請檢查網路連線後再試。",
  "Could not download or start the full installer. Check your connection and try again.",
  "完全なインストーラーをダウンロードまたは起動できませんでした。接続を確認して再試行してください。",
  "전체 설치 프로그램을 다운로드하거나 시작할 수 없습니다. 연결을 확인하고 다시 시도하세요.",
  "Impossible de télécharger ou de lancer l’installateur complet. Vérifiez la connexion et réessayez.",
  "Das vollständige Installationsprogramm konnte nicht heruntergeladen oder gestartet werden. Verbindung prüfen und erneut versuchen.",
  "No se pudo descargar o iniciar el instalador completo. Comprueba la conexión e inténtalo de nuevo.")

X(S_PATH,
  "安装到 %s", "安裝到 %s", "Install to %s", "インストール先：%s", "설치 위치: %s", "Installer dans %s",
  "Installieren in %s", "Instalar en %s")
X(S_BROWSE,
  "更改位置…", "變更位置…", "Change folder…", "場所を変更…", "위치 변경…", "Changer le dossier…",
  "Ordner ändern…", "Cambiar carpeta…")
X(S_AUTOSTART,
  "开机启动", "開機啟動", "Start with Windows", "Windows 起動時に実行", "Windows 시작 시 실행",
  "Lancer au démarrage", "Mit Windows starten", "Iniciar con Windows")
X(S_OCR,
  "同时安装文字识别模块（另下载 12 MB）", "同時安裝文字辨識模組（另下載 12 MB）", "Also install text recognition (12 MB download)",
  "文字認識モジュールも導入 (12 MB ダウンロード)", "텍스트 인식 모듈도 설치 (12 MB 다운로드)",
  "Installer aussi la reconnaissance de texte (12 Mo)", "Texterkennung mitinstallieren (12 MB Download)",
  "Instalar también el reconocimiento de texto (12 MB)")
X(S_INSTALL, "安装", "安裝", "Install", "インストール", "설치", "Installer", "Installieren", "Instalar")
X(S_CANCEL, "取消", "取消", "Cancel", "キャンセル", "취소", "Annuler", "Abbrechen", "Cancelar")
X(S_DONE_OWN,
  "装好了，SnapRail 已在后台运行。", "裝好了，SnapRail 已在背景執行。",
  "Done. SnapRail is running in the background.", "完了しました。SnapRail はバックグラウンドで実行中です。",
  "설치 완료. SnapRail가 백그라운드에서 실행 중입니다.", "C'est prêt. SnapRail tourne en arrière-plan.",
  "Fertig. SnapRail läuft im Hintergrund.", "Listo. SnapRail se ejecuta en segundo plano.")
X(S_DONE,
  "装好了，按 F1 截图，按 F3 贴图。", "裝好了，按 F1 截圖，按 F3 貼圖。",
  "Done. Press F1 to capture, F3 to pin.", "完了しました。F1 でキャプチャ、F3 でピン留めできます。",
  "설치 완료. 캡처는 F1, 고정은 F3입니다.", "C'est prêt. F1 pour capturer, F3 pour épingler.",
  "Fertig. F1 zum Aufnehmen, F3 zum Anheften.", "Listo. F1 para capturar, F3 para fijar.")
X(S_FINISH, "完成", "完成", "Finish", "完了", "완료", "Terminer", "Fertig", "Finalizar")
X(S_FAILED,
  "安装失败：无法写入程序文件。", "安裝失敗：無法寫入程式檔案。",
  "Install failed: cannot write the program files.",
  "インストールに失敗しました。プログラムファイルを書き込めません。",
  "설치 실패: 프로그램 파일을 쓸 수 없습니다.",
  "Échec de l'installation : impossible d'écrire les fichiers du programme.",
  "Installation fehlgeschlagen: Programmdateien lassen sich nicht schreiben.",
  "Error al instalar: no se pueden escribir los archivos del programa.")
/* also the name of the Start menu shortcut (install.h) */
X(UNINST_TITLE,
  "卸载 SnapRail", "解除安裝 SnapRail", "Uninstall SnapRail", "SnapRail のアンインストール", "SnapRail 제거",
  "Désinstaller SnapRail", "SnapRail deinstallieren", "Desinstalar SnapRail")

#else

X(FONT, "Microsoft YaHei UI", "Microsoft JhengHei UI", "Segoe UI", "Yu Gothic UI", "Malgun Gothic", "Segoe UI",
  "Segoe UI", "Segoe UI")

/* The GUI executable also exposes the CLI and shares its replies. */
X(CANNOT_START,
  "无法启动 SnapRail.exe\n", "無法啟動 SnapRail.exe\n", "Cannot start SnapRail.exe\n",
  "SnapRail.exe を起動できません\n", "SnapRail.exe를 시작할 수 없습니다\n", "Impossible de lancer SnapRail.exe\n",
  "SnapRail.exe lässt sich nicht starten\n", "No se puede iniciar SnapRail.exe\n")
X(START_FAILED,
  "SnapRail.exe 没有正常启动\n", "SnapRail.exe 沒有正常啟動\n", "SnapRail.exe did not start properly\n",
  "SnapRail.exe が正常に起動しませんでした\n", "SnapRail.exe가 제대로 시작되지 않았습니다\n",
  "SnapRail.exe n'a pas démarré correctement\n", "SnapRail.exe ist nicht richtig gestartet\n",
  "SnapRail.exe no se inició correctamente\n")
X(UPD_USAGE,
  "用法：SnapRail update [--install] [--json]\n", "用法：SnapRail update [--install] [--json]\n",
  "Usage: SnapRail update [--install] [--json]\n", "使い方：SnapRail update [--install] [--json]\n",
  "사용법: SnapRail update [--install] [--json]\n", "Usage : SnapRail update [--install] [--json]\n",
  "Aufruf: SnapRail update [--install] [--json]\n", "Uso: SnapRail update [--install] [--json]\n")
X(DOWNLOADING,
  "正在下载新版本...\n", "正在下載新版本...\n", "Downloading the new version...\n", "新バージョンをダウンロード中...\n",
  "새 버전 다운로드 중...\n", "Téléchargement de la nouvelle version...\n", "Neue Version wird heruntergeladen...\n",
  "Descargando la nueva versión...\n")
X(UPDATED,
  "已更新到 %s\n", "已更新到 %s\n", "Updated to %s\n", "%s に更新しました\n", "업데이트 완료: %s\n",
  "Mis à jour vers %s\n", "Auf %s aktualisiert\n", "Actualizado a %s\n")
X(NET_FAILED,
  "检查失败，请检查网络\n", "檢查失敗，請確認網路\n", "Check failed. Is the network up?\n", "確認に失敗しました。ネットワークを確認してください\n",
  "확인 실패. 네트워크를 확인하세요\n", "Échec de la recherche. Vérifiez le réseau\n",
  "Suche fehlgeschlagen. Netzwerk prüfen\n", "Error al buscar. Revisa la conexión\n")
X(UPD_FAILED,
  "更新失败，请稍后再试\n", "更新失敗，請稍後再試\n", "Update failed. Try again later\n", "更新に失敗しました。後でもう一度お試しください\n",
  "업데이트 실패. 나중에 다시 시도하세요\n", "Échec de la mise à jour. Réessayez plus tard\n",
  "Update fehlgeschlagen. Später erneut versuchen\n", "Error al actualizar. Inténtalo más tarde\n")
X(PORTABLE_NEWER,
  "有新版本 %s（现在是 %s）。运行 SnapRail update --install 可在本地更新：%s\n",
  "有新版本 %s（目前是 %s）。运行 SnapRail update --install 可在本地更新：%s\n",
  "New version %s (this is %s). Run SnapRail update --install to update locally: %s\n",
  "新バージョン %s があります（現在は %s）。SnapRail update --install でローカル更新できます：%s\n",
  "새 버전 %s (현재 %s). SnapRail update --install로 로컬 업데이트: %s\n",
  "Nouvelle version %s (actuelle : %s). Exécutez SnapRail update --install pour mettre à jour localement : %s\n",
  "Neue Version %s (installiert: %s). Mit SnapRail update --install lokal aktualisieren: %s\n",
  "Nueva versión %s (actual: %s). Ejecuta SnapRail update --install para actualizar localmente: %s\n")
X(NEWER,
  "有新版本 %s（现在是 %s），运行 SnapRail update --install 安装\n",
  "有新版本 %s（現在是 %s），執行 SnapRail update --install 安裝\n",
  "New version %s (this is %s). Run SnapRail update --install to install it\n",
  "新バージョン %s があります（現在は %s）。SnapRail update --install でインストールできます\n",
  "새 버전 %s (현재 %s). SnapRail update --install로 설치하세요\n",
  "Nouvelle version %s (actuelle : %s). Lancez SnapRail update --install pour l'installer\n",
  "Neue Version %s (installiert: %s). Mit SnapRail update --install installieren\n",
  "Nueva versión %s (actual: %s). Ejecuta SnapRail update --install para instalarla\n")
X(NO_RELEASE,
  "还没有发布的版本\n", "還沒有發布的版本\n", "No release yet\n", "まだリリースがありません\n",
  "아직 공개된 버전이 없습니다\n", "Aucune version publiée\n", "Noch keine Version veröffentlicht\n", "Aún no hay versiones\n")
X(LATEST,
  "已是最新版本 %s\n", "已是最新版本 %s\n", "%s is the latest version\n", "%s は最新バージョンです\n",
  "최신 버전입니다 (%s)\n", "%s est la dernière version\n", "%s ist die neueste Version\n", "%s es la última versión\n")
X(NOT_RUNNING,
  "SnapRail 没有在运行\n", "SnapRail 沒有在執行\n", "SnapRail is not running\n", "SnapRail は起動していません\n",
  "SnapRail가 실행 중이 아닙니다\n", "SnapRail n'est pas lancé\n", "SnapRail läuft nicht\n", "SnapRail no está en ejecución\n")
X(GONE,
  "SnapRail 在截图结束前退出了\n", "SnapRail 在截圖結束前結束了\n", "SnapRail quit before the capture ended\n",
  "キャプチャの終了前に SnapRail が終了しました\n", "캡처가 끝나기 전에 SnapRail가 종료되었습니다\n",
  "SnapRail s'est fermé avant la fin de la capture\n", "SnapRail wurde vor dem Ende der Aufnahme beendet\n",
  "SnapRail se cerró antes de terminar la captura\n")
X(NO_CONNECT,
  "无法连接 SnapRail 后台进程\n", "無法連線到 SnapRail 背景處理程序\n",
  "Cannot reach the SnapRail background process\n", "SnapRail のバックグラウンドプロセスに接続できません\n",
  "SnapRail 백그라운드 프로세스에 연결할 수 없습니다\n", "Impossible de joindre le processus d'arrière-plan de SnapRail\n",
  "Der Hintergrundprozess von SnapRail ist nicht erreichbar\n", "No se puede conectar con el proceso en segundo plano de SnapRail\n")

/* ---- replies to commands (main.c) ---- */
X(ERR_MISSING_VALUE,
  "%s 后面缺少参数值\n", "%s 後面缺少參數值\n", "%s needs a value\n", "%s に値がありません\n",
  "%s 뒤에 값이 없습니다\n", "%s : valeur manquante\n", "%s braucht einen Wert\n", "%s necesita un valor\n")
X(ERR_UNKNOWN_ARG,
  "不认识的参数：%s（用 SnapRail help 查看用法）\n", "未知的參數：%s（用 SnapRail help 查看用法）\n",
  "Unknown option: %s (see SnapRail help)\n", "不明なオプション：%s（使い方は SnapRail help）\n",
  "알 수 없는 옵션: %s (SnapRail help 참고)\n", "Option inconnue : %s (voir SnapRail help)\n",
  "Unbekannte Option: %s (siehe SnapRail help)\n", "Opción desconocida: %s (ver SnapRail help)\n")
X(ERR_BAD_HOTKEY,
  "无法识别的热键：%s（例：F1、Ctrl+Alt+A、Shift+F3、none）\n",
  "無法辨識的快速鍵：%s（例：F1、Ctrl+Alt+A、Shift+F3、none）\n",
  "Bad hotkey: %s (e.g. F1, Ctrl+Alt+A, Shift+F3, none)\n",
  "無効なホットキー：%s（例：F1、Ctrl+Alt+A、Shift+F3、none）\n",
  "잘못된 단축키: %s (예: F1, Ctrl+Alt+A, Shift+F3, none)\n",
  "Raccourci invalide : %s (ex. F1, Ctrl+Alt+A, Shift+F3, none)\n",
  "Ungültiges Tastenkürzel: %s (z. B. F1, Ctrl+Alt+A, Shift+F3, none)\n",
  "Atajo no válido: %s (p. ej. F1, Ctrl+Alt+A, Shift+F3, none)\n")
X(ERR_GDI_DXGI,
  "--gdi 和 --dxgi 只能选一个\n", "--gdi 和 --dxgi 只能選一個\n", "Use --gdi or --dxgi, not both\n",
  "--gdi と --dxgi は同時に使えません\n", "--gdi와 --dxgi는 함께 쓸 수 없습니다\n",
  "--gdi ou --dxgi, pas les deux\n", "Nur --gdi oder --dxgi, nicht beides\n", "Usa --gdi o --dxgi, no ambos\n")
/* status: the hotkey labels in the order of HK_*, at most 15 columns wide */
X(ST_HK_CAPTURE,
  "截图热键", "截圖快速鍵", "Capture key", "キャプチャキー", "캡처 단축키", "Touche capture", "Aufnahmetaste",
  "Atajo capturar")
X(ST_HK_COPY,
  "截屏复制热键", "截圖複製快速鍵", "Capture & copy", "撮影とコピー", "캡처 및 복사", "Capturer/copier", "Aufn. & kopieren",
  "Capturar/copiar")
X(ST_HK_QUICK,
  "快速截屏热键", "快速截圖快速鍵", "Quick capture", "クイック撮影", "빠른 캡처", "Capture rapide", "Schnellaufnahme",
  "Captura rápida")
X(ST_HK_PIN,
  "贴图热键", "貼圖快速鍵", "Pin key", "ピン留めキー", "고정 단축키", "Touche épingle", "Pin-Taste",
  "Atajo fijar")
X(ST_HK_TOGGLE,
  "显示/隐藏贴图", "隱藏/顯示貼圖", "Show/hide pins", "ピン表示切替", "고정 표시/숨김", "Voir/masquer",
  "Pins ein/aus", "Ver/ocultar")
X(ST_HK_OCR, "识别文字热键", "辨識文字快速鍵", "Read text key", "文字認識キー", "인식 단축키", "Touche texte", "Texttaste", "Atajo texto")
X(ST_HK_OCRCOPY, "复制文字热键", "複製文字快速鍵", "Copy text key", "文字コピーキー", "복사 단축키", "Touche copie", "Kopiertaste",
  "Atajo copiar")
X(ST_HK_PICK,
  "取色器热键", "取色器快速鍵", "Picker key", "カラーピッカーキー", "색상 추출 단축키", "Touche pipette",
  "Farbwähler-Taste", "Atajo cuentagotas")
X(ST_HK_RECORD,
  "录屏热键", "螢幕錄影快速鍵", "Recording key", "録画キー", "녹화 단축키", "Touche enregistrement",
  "Bildschirmaufnahme-Taste", "Atajo grabar")
X(ST_RUNNING,
  "SnapRail %s 正在后台运行（PID %lu）\n", "SnapRail %s 正在背景執行（PID %lu）\n",
  "SnapRail %s is running (PID %lu)\n", "SnapRail %s 実行中（PID %lu）\n", "SnapRail %s 실행 중 (PID %lu)\n",
  "SnapRail %s est lancé (PID %lu)\n", "SnapRail %s läuft (PID %lu)\n", "SnapRail %s en ejecución (PID %lu)\n")
X(UNSET, "未设置", "未設定", "None", "未設定", "없음", "Aucun", "Nicht belegt", "Sin asignar")
X(ST_HK_FAILED,
  "（注册失败：可能已被其他程序占用）", "（註冊失敗：可能已被其他程式佔用）",
  " (failed: another app may be using it)", "（登録失敗：他のアプリが使用中かもしれません）",
  " (등록 실패: 다른 앱이 사용 중일 수 있음)", " (échec : peut-être pris par une autre appli)",
  " (fehlgeschlagen: evtl. von anderer App belegt)", " (falló: puede que lo use otra app)")
X(ST_BACKEND,
  "截屏方式", "截圖方式", "Capture mode", "キャプチャ方式", "캡처 방식", "Mode capture", "Aufnahmemodus",
  "Modo de captura")
X(ST_DXGI,
  "DXGI 显卡直读", "DXGI 顯示卡直讀", "DXGI (GPU)", "DXGI（GPU 直接取得）", "DXGI (GPU)", "DXGI (GPU)",
  "DXGI (GPU)", "DXGI (GPU)")
X(ST_DXGI_STARTING,
  "DXGI 初始化中", "DXGI 初始化中", "DXGI starting", "DXGI 初期化中", "DXGI 초기화 중", "DXGI démarre",
  "DXGI startet", "Iniciando DXGI")
X(ST_DXGI_IDLE,
  "DXGI 空闲休眠", "DXGI 閒置休眠", "DXGI idle", "DXGI 待機中", "DXGI 대기 중", "DXGI en veille",
  "DXGI im Ruhezustand", "DXGI en reposo")
X(ST_PINS, "贴图数量", "貼圖數量", "Pins", "ピンの数", "고정 이미지 수", "Épingles", "Pins", "Fijadas")
X(ST_LAST,
  "上次截图", "上次截圖", "Last capture", "前回", "마지막 캡처", "Dernière fois", "Letzte Aufnahme",
  "Última captura")
/* "<1> 12.3 <2> 4.5 <3> 6.7 <4>" */
X(ST_LAST_1,
  "热键到画面出现 ", "快速鍵到畫面出現 ", "key to screen ", "キーから表示まで ", "키 입력부터 표시까지 ",
  "de la touche à l'écran ", "Taste bis Bild ", "de tecla a pantalla ")
X(ST_LAST_2, " ms（抓屏 ", " ms（擷取 ", " ms (grab ", " ms（取得 ", " ms (캡처 ", " ms (capture ", " ms (Erfassen ",
  " ms (captura ")
X(ST_LAST_3, "，绘制 ", "，繪製 ", ", draw ", "、描画 ", ", 그리기 ", ", dessin ", ", Zeichnen ", ", dibujo ")
X(ST_LAST_4, "）\n", "）\n", ")\n", "）\n", ")\n", ")\n", ")\n", ")\n")
/* tray icon tooltip */
X(TRAY_CAPTURE,
  "\n截屏 %s", "\n截圖 %s", "\nCapture %s", "\nキャプチャ %s", "\n캡처 %s", "\nCapturer %s", "\nAufnehmen %s",
  "\nCapturar %s")
X(TRAY_PIN,
  "\n贴图 %s", "\n貼圖 %s", "\nPin %s", "\nピン留め %s", "\n고정 %s", "\nÉpingler %s", "\nAnheften %s",
  "\nFijar %s")
X(UPD_BALLOON_TITLE,
  "SnapRail 有新版本", "SnapRail 有新版本", "SnapRail update", "SnapRail の新バージョン", "SnapRail 새 버전",
  "Mise à jour de SnapRail", "SnapRail-Update", "Actualización de SnapRail")
X(UPD_BALLOON_TEXT,
  "%s 已发布，点这里更新。", "%s 已發布，點這裡更新。", "%s is out. Click to update.",
  "%s が公開されました。クリックで更新できます。", "%s 출시. 클릭하여 업데이트하세요.",
  "%s est disponible. Cliquez pour mettre à jour.", "%s ist da. Zum Aktualisieren klicken.",
  "%s disponible. Haz clic para actualizar.")
X(CAP_FAILED,
  "截屏失败\n", "截圖失敗\n", "Capture failed\n", "キャプチャに失敗しました\n", "캡처 실패\n",
  "Échec de la capture\n", "Aufnahme fehlgeschlagen\n", "Error al capturar\n")
X(CAP_OUTSIDE,
  "区域不在屏幕范围内\n", "區域不在螢幕範圍內\n", "The area is off screen\n", "範囲が画面の外です\n",
  "영역이 화면 밖입니다\n", "Zone hors de l'écran\n", "Bereich liegt außerhalb des Bildschirms\n",
  "Zona fuera de la pantalla\n")
X(NO_MEMORY,
  "内存不足\n", "記憶體不足\n", "Out of memory\n", "メモリ不足\n", "메모리 부족\n", "Mémoire insuffisante\n",
  "Zu wenig Speicher\n", "Memoria insuficiente\n")
/* "<1> 4.5 <2>" */
X(CAP_DONE_1,
  "已截取 %d×%d（抓屏 ", "已截圖 %d×%d（擷取 ", "Captured %d×%d (grab ", "%d×%d をキャプチャしました（取得 ",
  "%d×%d 캡처됨 (캡처 ", "Capturé %d×%d (capture ", "%d×%d aufgenommen (Erfassen ", "Capturado %d×%d (captura ")
X(CAP_DONE_2, " ms）\n", " ms）\n", " ms)\n", " ms）\n", " ms)\n", " ms)\n", " ms)\n", " ms)\n")
X(SAVED,
  "已保存：%s\n", "已儲存：%s\n", "Saved: %s\n", "保存しました：%s\n", "저장됨: %s\n", "Enregistré : %s\n",
  "Gespeichert: %s\n", "Guardado: %s\n")
X(SAVE_FAILED,
  "保存失败：%s\n", "儲存失敗：%s\n", "Save failed: %s\n", "保存に失敗しました：%s\n", "저장 실패: %s\n",
  "Échec de l'enregistrement : %s\n", "Speichern fehlgeschlagen: %s\n", "Error al guardar: %s\n")
X(COPIED,
  "已复制到剪贴板\n", "已複製到剪貼簿\n", "Copied to the clipboard\n", "クリップボードにコピーしました\n",
  "클립보드에 복사됨\n", "Copié dans le presse-papiers\n", "In die Zwischenablage kopiert\n",
  "Copiado al portapapeles\n")
X(COPY_FAILED,
  "复制到剪贴板失败\n", "複製到剪貼簿失敗\n", "Copy to the clipboard failed\n",
  "クリップボードへのコピーに失敗しました\n", "클립보드 복사 실패\n", "Échec de la copie\n",
  "Kopieren fehlgeschlagen\n", "Error al copiar\n")
X(PINNED,
  "已贴到屏幕\n", "已貼到螢幕\n", "Pinned to the screen\n", "画面にピン留めしました\n", "화면에 고정됨\n",
  "Épinglé à l'écran\n", "Angeheftet\n", "Fijado en pantalla\n")
X(PIN_FAILED,
  "贴图失败\n", "貼圖失敗\n", "Pin failed\n", "ピン留めに失敗しました\n", "고정 실패\n",
  "Échec de l'épinglage\n", "Anheften fehlgeschlagen\n", "Error al fijar\n")
X(CAPTURING,
  "正在截图中\n", "正在截圖\n", "A capture is in progress\n", "キャプチャ中です\n", "캡처 중입니다\n",
  "Capture en cours\n", "Eine Aufnahme läuft bereits\n", "Captura en curso\n")
/* `capture --wait`: how the capture ended */
X(CAP_SEL,
  "已截取 %d×%d\n", "已截圖 %d×%d\n", "Captured %d×%d\n", "%d×%d をキャプチャしました\n", "%d×%d 캡처됨\n",
  "Capturé %d×%d\n", "%d×%d aufgenommen\n", "Capturado %d×%d\n")
X(ERR_NEED_RECT,
  "--out / --clip / --pin 需要和 --rect 或 --full 一起用\n",
  "--out / --clip / --pin 需要和 --rect 或 --full 一起用\n",
  "--out / --clip / --pin need --rect or --full\n", "--out / --clip / --pin には --rect か --full が必要です\n",
  "--out / --clip / --pin은 --rect 또는 --full과 함께 써야 합니다\n",
  "--out / --clip / --pin exigent --rect ou --full\n", "--out / --clip / --pin brauchen --rect oder --full\n",
  "--out / --clip / --pin requieren --rect o --full\n")
X(CAP_CANNOT,
  "无法开始截图\n", "無法開始截圖\n", "Cannot start a capture\n", "キャプチャを開始できません\n",
  "캡처를 시작할 수 없습니다\n", "Impossible de lancer la capture\n", "Aufnahme lässt sich nicht starten\n",
  "No se puede iniciar la captura\n")
X(ERR_RECT,
  "--rect 的格式是 X,Y,宽,高，例如 --rect 0,0,800,600\n", "--rect 的格式是 X,Y,寬,高，例如 --rect 0,0,800,600\n",
  "--rect takes X,Y,width,height, e.g. --rect 0,0,800,600\n",
  "--rect の形式は X,Y,幅,高さ です（例：--rect 0,0,800,600）\n",
  "--rect 형식은 X,Y,너비,높이입니다 (예: --rect 0,0,800,600)\n",
  "--rect attend X,Y,largeur,hauteur, ex. --rect 0,0,800,600\n",
  "--rect erwartet X,Y,Breite,Höhe, z. B. --rect 0,0,800,600\n",
  "--rect usa X,Y,ancho,alto, p. ej. --rect 0,0,800,600\n")
X(ERR_READ_IMAGE,
  "无法读取图片：%s\n", "無法讀取圖片：%s\n", "Cannot read the image: %s\n", "画像を読み込めません：%s\n",
  "이미지를 읽을 수 없습니다: %s\n", "Image illisible : %s\n", "Bild nicht lesbar: %s\n",
  "No se puede leer la imagen: %s\n")
X(CLIP_EMPTY,
  "剪贴板里没有图片或文字\n", "剪貼簿裡沒有圖片或文字\n", "No image or text in the clipboard\n",
  "クリップボードに画像もテキストもありません\n", "클립보드에 이미지나 텍스트가 없습니다\n",
  "Ni image ni texte dans le presse-papiers\n", "Kein Bild oder Text in der Zwischenablage\n",
  "No hay imagen ni texto en el portapapeles\n")
/* the same while text is not pinned (G_PIN_TEXT off) */
X(CLIP_NO_IMAGE,
  "剪贴板里没有图片\n", "剪貼簿裡沒有圖片\n", "No image in the clipboard\n", "クリップボードに画像がありません\n",
  "클립보드에 이미지가 없습니다\n", "Aucune image dans le presse-papiers\n", "Kein Bild in der Zwischenablage\n",
  "No hay ninguna imagen en el portapapeles\n")
X(CLIP_FAILED,
  "读取剪贴板失败\n", "讀取剪貼簿失敗\n", "Cannot read the clipboard\n", "クリップボードを読み取れません\n",
  "클립보드를 읽을 수 없습니다\n", "Presse-papiers illisible\n", "Zwischenablage nicht lesbar\n",
  "No se puede leer el portapapeles\n")
X(PIN_DONE,
  "已贴图 %d×%d\n", "已貼圖 %d×%d\n", "Pinned %d×%d\n", "%d×%d をピン留めしました\n", "%d×%d 고정됨\n",
  "Épinglé %d×%d\n", "%d×%d angeheftet\n", "Fijado %d×%d\n")
X(QUIT_DONE,
  "SnapRail 已退出\n", "SnapRail 已結束\n", "SnapRail has quit\n", "SnapRail を終了しました\n",
  "SnapRail 종료됨\n", "SnapRail est fermé\n", "SnapRail beendet\n", "SnapRail se ha cerrado\n")
X(ERR_SETTINGS,
  "无法打开首选项\n", "無法開啟偏好設定\n", "Cannot open Settings\n", "設定を開けません\n",
  "설정을 열 수 없습니다\n", "Impossible d'ouvrir les préférences\n", "Einstellungen lassen sich nicht öffnen\n",
  "No se pueden abrir los ajustes\n")
X(ERR_UNKNOWN_CMD,
  "不认识的命令：%s（用 SnapRail help 查看用法）\n", "未知的指令：%s（用 SnapRail help 查看用法）\n",
  "Unknown command: %s (see SnapRail help)\n", "不明なコマンド：%s（使い方は SnapRail help）\n",
  "알 수 없는 명령: %s (SnapRail help 참고)\n", "Commande inconnue : %s (voir SnapRail help)\n",
  "Unbekannter Befehl: %s (siehe SnapRail help)\n", "Comando desconocido: %s (ver SnapRail help)\n")

/* ---- tray menu ---- */
X(M_CAPTURE, "截屏", "截圖", "Capture", "キャプチャ", "캡처", "Capturer", "Aufnehmen", "Capturar")
X(M_PIN, "贴图", "貼圖", "Pin", "ピン留め", "고정", "Épingler", "Anheften", "Fijar")
X(M_SHOW_PINS,
  "显示所有贴图", "顯示所有貼圖", "Show all pins", "すべてのピンを表示", "고정 이미지 모두 표시",
  "Afficher les épingles", "Alle Pins einblenden", "Mostrar las fijadas")
X(M_HIDE_PINS,
  "隐藏所有贴图", "隱藏所有貼圖", "Hide all pins", "すべてのピンを隠す", "고정 이미지 모두 숨기기",
  "Masquer les épingles", "Alle Pins ausblenden", "Ocultar las fijadas")
X(M_CLOSE_PINS,
  "关闭所有贴图", "關閉所有貼圖", "Close all pins", "すべてのピンを閉じる", "고정 이미지 모두 닫기",
  "Fermer les épingles", "Alle Pins schließen", "Cerrar las fijadas")
X(M_DISABLE_HK,
  "禁用快捷键", "停用快速鍵", "Disable hotkeys", "ホットキーを無効化", "단축키 비활성화",
  "Désactiver les raccourcis", "Tastenkürzel deaktivieren", "Desactivar atajos")
X(M_SETTINGS, "首选项...", "偏好設定...", "Settings...", "設定...", "설정...", "Préférences...",
  "Einstellungen...", "Ajustes...")
X(M_HELP, "帮助", "說明", "Help", "ヘルプ", "도움말", "Aide", "Hilfe", "Ayuda")
X(M_UPDATE,
  "检查更新", "檢查更新", "Check for updates", "更新を確認", "업데이트 확인", "Rechercher des mises à jour",
  "Nach Updates suchen", "Buscar actualizaciones")
X(M_ABOUT,
  "关于 SnapRail", "關於 SnapRail", "About SnapRail", "SnapRail について", "SnapRail 정보",
  "À propos de SnapRail", "Über SnapRail", "Acerca de SnapRail")
X(M_EXIT, "退出", "結束", "Quit", "終了", "종료", "Quitter", "Beenden", "Salir")
X(TAGLINE,
  "轻量、快速的截图与贴图工具", "輕量、快速的截圖與貼圖工具", "A light, fast screenshot and pin tool",
  "軽くて速いスクリーンショット＆ピン留めツール", "가볍고 빠른 화면 캡처, 고정 도구",
  "Captures et épingles, légères et rapides", "Schlank und schnell: Screenshots und Pins",
  "Capturar y fijar, rápido y ligero")
X(HK_WARN_1,
  "有热键注册失败，可能已被其他程序（比如 Snipaste）占用：\n\n",
  "有快速鍵註冊失敗，可能已被其他程式（例如 Snipaste）佔用：\n\n",
  "Some hotkeys could not be registered. Another app (Snipaste, say) may be using them:\n\n",
  "登録できないホットキーがあります。他のアプリ（Snipaste など）が使用中かもしれません：\n\n",
  "일부 단축키를 등록하지 못했습니다. 다른 앱(예: Snipaste)이 사용 중일 수 있습니다:\n\n",
  "Raccourcis indisponibles, peut-être pris par une autre appli (Snipaste, par exemple) :\n\n",
  "Einige Tastenkürzel sind schon belegt, evtl. von einer anderen App (etwa Snipaste):\n\n",
  "No se pudieron registrar algunos atajos. Puede que otra app (como Snipaste) los use:\n\n")
X(HK_WARN_2,
  "\n可以在托盘图标的首选项里换一个。", "\n可以在系統匣圖示的偏好設定裡換一個。",
  "\nChange them in Settings, from the tray icon.", "\nトレイアイコンの設定から変更できます。",
  "\n트레이 아이콘의 설정에서 바꿀 수 있습니다.",
  "\nChangez-les dans les préférences, depuis l'icône de la zone de notification.",
  "\nÄndern lassen sie sich in den Einstellungen über das Tray-Symbol.",
  "\nCámbialos en los ajustes, desde el icono de la bandeja.")

/* ---- preferences (settings.c, SnapRail.rc) ---- */
X(SETTINGS_TITLE,
  "SnapRail 首选项", "SnapRail 偏好設定", "SnapRail Settings", "SnapRail 設定", "SnapRail 설정",
  "Préférences de SnapRail", "SnapRail-Einstellungen", "Ajustes de SnapRail")
X(SHORTCUTS_TITLE,
  "SnapRail 快捷键", "SnapRail 快速鍵", "SnapRail Shortcuts", "SnapRail ショートカット", "SnapRail 단축키",
  "Raccourcis de SnapRail", "SnapRail-Tastenkürzel", "Atajos de SnapRail")
/* the tabs, in the order of PG_* */
X(TAB_GENERAL, "常规", "一般", "General", "全般", "일반", "Général", "Allgemein", "General")
X(TAB_CAPTURE, "截图", "截圖", "Capture", "キャプチャ", "캡처", "Capture", "Aufnahme", "Captura")
X(TAB_HOTKEYS, "快捷键", "快速鍵", "Hotkeys", "ホットキー", "단축키", "Raccourcis", "Tasten", "Atajos")
X(TAB_UPDATE, "更新", "更新", "Update", "更新", "업데이트", "Mise à jour", "Update", "Actualización")
X(TAB_OCR, "文字识别", "文字辨識", "OCR", "OCR", "OCR", "OCR", "OCR", "OCR")
X(TAB_QR, "二维码", "QR", "QR", "QR", "QR", "QR", "QR", "QR")
X(TAB_FORMULA, "公式识别", "公式辨識", "Formula", "数式認識", "수식 인식", "Formule", "Formel", "Fórmulas")
X(TAB_RACK, "晾衣架", "晾衣架", "Pin rack", "ピンラック", "이미지 보관대", "Porte-images", "Bilderablage", "Estante de imágenes")
X(TAB_ABOUT, "关于", "關於", "About", "情報", "정보", "À propos", "Info", "Acerca de")
X(G_AUTOSTART,
  "开机启动", "開機啟動", "Start with Windows", "Windows 起動時に実行", "Windows 시작 시 실행",
  "Lancer au démarrage", "Mit Windows starten", "Iniciar con Windows")
X(G_TRAY,
  "显示托盘图标", "顯示系統匣圖示", "Show the tray icon", "トレイアイコンを表示", "트레이 아이콘 표시",
  "Icône dans la zone de notification", "Tray-Symbol anzeigen", "Mostrar el icono de la bandeja")
X(G_TRAY_HIDDEN,
  "托盘图标已隐藏 打开首选项的方法：\n\t1- 再次运行SnapRail.exe\n\t2- 贴图时 右键菜单打开首选项",
  "系統匣圖示已隱藏 開啟偏好設定的方法：\n\t1- 再次執行SnapRail.exe\n\t2- 貼圖時 右鍵選單開啟偏好設定",
  "The tray icon is hidden. To open Settings:\n\t1- Start SnapRail.exe again\n\t2- Right-click a pin and choose Settings",
  "トレイアイコンを非表示にしました。設定を開く方法：\n\t1- SnapRail.exe をもう一度起動する\n\t2- ピン留めを右クリックして設定を開く",
  "트레이 아이콘을 숨겼습니다. 설정을 여는 방법:\n\t1- SnapRail.exe를 다시 실행\n\t2- 고정 이미지를 마우스 오른쪽 버튼으로 클릭하고 설정 선택",
  "L'icône est masquée. Pour ouvrir les préférences :\n\t1- Relancez SnapRail.exe\n\t2- Clic droit sur une épingle, puis Préférences",
  "Das Tray-Symbol ist ausgeblendet. So öffnen Sie die Einstellungen:\n\t1- SnapRail.exe erneut starten\n\t2- Rechtsklick auf einen Pin, dann Einstellungen",
  "El icono está oculto. Para abrir los ajustes:\n\t1- Vuelve a iniciar SnapRail.exe\n\t2- Clic derecho en una imagen fijada y elige Ajustes")
X(G_PIN_TOP,
  "贴图置顶", "貼圖置頂", "Keep pins on top", "ピンを常に手前に表示", "고정 이미지를 항상 위에",
  "Épingles toujours au premier plan", "Pins immer im Vordergrund", "Imágenes fijadas siempre visibles")
X(G_PIN_TEXT,
  "剪贴板文字贴图", "剪貼簿文字貼圖", "Pin clipboard text", "クリップボードのテキストをピン留めする",
  "클립보드의 텍스트 고정", "Épingler le texte du presse-papiers", "Text aus der Zwischenablage anheften",
  "Fijar el texto del portapapeles")
X(G_LANG, "语言:", "語言:", "Language:", "言語:", "언어:", "Langue :", "Sprache:", "Idioma:")
X(G_LANG_AUTO, "自动（%s）", "自動（%s）", "Auto (%s)", "自動（%s）", "자동 (%s)", "Auto (%s)", "Automatisch (%s)",
  "Automático (%s)")
X(G_THEME, "外观主题", "外觀主題", "Theme", "テーマ", "테마", "Thème", "Design", "Tema")
X(G_THEME_AUTO, "跟随系统", "跟隨系統", "Same as Windows", "Windows に合わせる", "Windows 설정 따름", "Comme Windows",
  "Wie Windows", "Como Windows")
X(G_THEME_LIGHT, "浅色", "淺色", "Light", "ライト", "밝게", "Clair", "Hell", "Claro")
X(G_THEME_DARK, "深色", "深色", "Dark", "ダーク", "어둡게", "Sombre", "Dunkel", "Oscuro")
X(G_INI_GROUP,
  "配置文件存储位置", "設定檔位置", "Settings file", "設定ファイルの場所", "설정 파일 위치",
  "Fichier de réglages", "Einstellungsdatei", "Archivo de ajustes")
X(G_PATH, "路径:", "路徑:", "Path:", "パス:", "경로:", "Chemin :", "Pfad:", "Ruta:")
X(G_OPEN_DIR,
  "打开所在文件夹", "開啟資料夾", "Open folder", "フォルダーを開く", "폴더 열기", "Ouvrir le dossier",
  "Ordner öffnen", "Abrir carpeta")
X(G_OPEN_INI, "打开配置文件", "開啟設定檔", "Open configuration file", "設定ファイルを開く", "설정 파일 열기", "Ouvrir le fichier de configuration", "Konfigurationsdatei öffnen", "Abrir archivo de configuración")
X(DEFAULTS, "恢复默认", "還原預設值", "Reset", "既定に戻す", "기본값 복원", "Réinitialiser", "Zurücksetzen",
  "Restablecer")
X(C_MODE, "截屏方式:", "截圖方式:", "Mode:", "方式:", "방식:", "Mode :", "Modus:", "Modo:")
X(C_DXGI, "极速（DXGI）", "極速（DXGI）", "Fast (DXGI)", "高速（DXGI）", "고속 (DXGI)", "Rapide (DXGI)",
  "Schnell (DXGI)", "Rápido (DXGI)")
X(C_GDI, "省内存（GDI）", "省記憶體（GDI）", "Low memory (GDI)", "省メモリ（GDI）", "메모리 절약 (GDI)",
  "Économe (GDI)", "Sparsam (GDI)", "Ligero (GDI)")
/* the tooltips of the two ways to capture */
X(C_DXGI_TIP,
  "直接读取显卡画面，常驻约 50 MB 驱动内存。", "直接讀取顯示卡畫面，驅動程式約佔 50 MB 記憶體。",
  "Reads the screen from the GPU and keeps about 50 MB of driver memory.",
  "GPU から画面を直接取得します。ドライバーが常時約 50 MB を使います。",
  "GPU에서 화면을 직접 읽으며 드라이버가 약 50MB를 계속 씁니다.",
  "Lit l'écran depuis le GPU, le pilote occupe environ 50 Mo.",
  "Liest das Bild von der GPU und belegt dauerhaft etwa 50 MB Treiberspeicher.",
  "Lee la pantalla desde la GPU y ocupa unos 50 MB de memoria del controlador.")
X(C_GDI_TIP,
  "不占额外内存，多屏高分辨率时会慢一些。", "不佔額外記憶體，多螢幕高解析度時會慢一些。",
  "Keeps no extra memory, but is a little slower on big screens.",
  "追加メモリは使いませんが、高解像度のマルチモニターでは少し遅くなります。",
  "추가 메모리는 없지만 고해상도 다중 모니터에서는 조금 느립니다.",
  "Aucune mémoire en plus, mais un peu plus lent sur de grands écrans.",
  "Kein zusätzlicher Speicher, aber auf großen Bildschirmen etwas langsamer.",
  "Sin memoria extra, pero algo más lento en pantallas grandes.")
/* what a capture offers under the mouse, in the order of DETECT_* */
X(C_DETECT, "自动识别:", "自動辨識:", "Detect:", "自動検出:", "자동 감지:", "Détection :", "Erkennung:", "Detección:")
X(C_DETECT_CONTROLS,
  "窗口和控件", "視窗和控制項", "Windows and controls", "ウィンドウとコントロール", "창과 컨트롤",
  "Fenêtres et contrôles", "Fenster und Steuerelemente", "Ventanas y controles")
X(C_DETECT_WINDOWS, "仅窗口", "僅視窗", "Windows only", "ウィンドウのみ", "창만", "Fenêtres seulement", "Nur Fenster",
  "Solo ventanas")
X(C_DETECT_ELEMENTS,
  "窗口和界面元素", "視窗和介面元素", "Windows and UI elements", "ウィンドウと UI 要素", "창과 UI 요소",
  "Fenêtres et éléments d'interface", "Fenster und Oberflächenelemente", "Ventanas y elementos de interfaz")
X(C_EXIT_ASK,
  "退出截图时确认", "結束截圖時確認", "Confirm when leaving capture", "キャプチャ終了時に確認する", "캡처를 종료할 때 확인",
  "Confirmer en quittant la capture", "Aufnahme nur nach Bestätigung verlassen",
  "Confirmar al salir de la captura")
X(C_EXIT_ASK_RIGHT,
  "右键退出截图时确认", "按右鍵結束截圖時確認", "Confirm exit with a right click", "右クリックで終了するときに確認する",
  "마우스 오른쪽 버튼으로 종료할 때 확인", "Confirmer la sortie par clic droit", "Beenden per Rechtsklick bestätigen",
  "Confirmar al salir con el botón derecho")
X(C_ASK_ALWAYS, "始终确认", "一律確認", "Always confirm", "常に確認", "항상 확인", "Toujours confirmer", "Immer bestätigen", "Confirmar siempre")
X(C_ASK_ESC, "仅 Esc 确认", "僅 Esc 確認", "Esc only", "Esc のみ", "Esc만", "Échap uniquement", "Nur Esc", "Solo Esc")
X(C_ASK_RIGHT, "仅右键确认", "僅右鍵確認", "Right click only", "右クリックのみ", "오른쪽 클릭만", "Clic droit uniquement", "Nur Rechtsklick", "Solo clic derecho")
X(C_ASK_OFF, "关闭", "關閉", "Off", "オフ", "끔", "Désactivé", "Aus", "Desactivado")
X(C_SAVE_DIR,
  "默认保存位置", "預設儲存位置", "Default save location", "既定の保存先", "기본 저장 위치",
  "Dossier d'enregistrement par défaut", "Standardspeicherort", "Carpeta de guardado predeterminada")
X(C_REC_DIR,
  "录屏保存位置", "錄影儲存位置", "Recording save location", "録画の保存先", "녹화 저장 위치",
  "Dossier des enregistrements", "Speicherort für Aufnahmen", "Carpeta de grabaciones")
X(C_REC_SAME,
  "（同默认保存位置）", "（同預設儲存位置）", "(same as the default)", "（既定の保存先と同じ）",
  "(기본 저장 위치와 같음)", "(comme le dossier par défaut)", "(wie der Standardspeicherort)",
  "(igual que la carpeta predeterminada)")
X(C_CHANGE, "更改…", "變更…", "Change…", "変更…", "변경…", "Changer…", "Ändern…", "Cambiar…")
X(C_NAME, "文件名格式:", "檔案名稱格式:", "File name format:", "ファイル名の形式:", "파일 이름 형식:", "Format du nom :",
  "Dateinamenformat:", "Formato del nombre:")
X(C_APP_NAME, "文件名前加上:", "檔案名稱前加上:", "Start the file name with:", "ファイル名の先頭に付ける:",
  "파일 이름 앞에 붙이기:", "Commencer le nom du fichier par :", "Dateinamen beginnen mit:",
  "Empezar el nombre del archivo con:")
/* what goes there, in the order of Config.app_title */
X(C_APP_PROGRAM, "程序名", "程式名稱", "the program's name", "プログラム名", "프로그램 이름", "le nom du programme",
  "dem Programmnamen", "el nombre del programa")
X(C_APP_TITLE, "窗口标题", "視窗標題", "the window's title", "ウィンドウのタイトル", "창 제목", "le titre de la fenêtre",
  "dem Fenstertitel", "el título de la ventana")
X(C_ALSO_SAVE,
  "复制或贴图时同时保存", "複製或貼圖時同時儲存", "Save a file when copying or pinning", "コピーやピン留め時にも保存する",
  "복사하거나 고정할 때 파일로도 저장", "Enregistrer aussi lors de la copie ou de l'épinglage",
  "Beim Kopieren oder Anheften auch speichern", "Guardar también al copiar o fijar")
/* the question itself (main.c): its text, its box, its button */
X(LEAVE_ASK,
  "确认退出本次截屏？", "確定要結束這次截圖嗎？", "Leave this capture?", "このキャプチャを終了しますか？", "이 캡처를 종료할까요?",
  "Quitter cette capture ?", "Diese Aufnahme verlassen?", "¿Salir de esta captura?")
X(LEAVE_KEEP, "下次按 Esc 退出时确认", "下次按 Esc 結束時確認", "Confirm next time I exit with Esc", "次回 Esc で終了するときに確認する",
  "다음에 Esc로 종료할 때 확인", "Confirmer la prochaine fois avec Échap", "Beim nächsten Beenden mit Esc nachfragen", "Confirmar la próxima vez que salga con Esc")
X(LEAVE_YES, "退出", "結束", "Leave", "終了", "종료", "Quitter", "Verlassen", "Salir")
X(LEAVE_STAY, "继续截图", "繼續截圖", "Keep capturing", "撮影を続ける", "캡처 계속", "Continuer la capture",
  "Aufnahme fortsetzen", "Seguir capturando")
X(LEAVE_EDIT_STAY, "继续编辑", "繼續編輯", "Keep editing", "編集を続ける", "편집 계속", "Continuer la retouche",
  "Weiter bearbeiten", "Seguir editando")
X(LEAVE_EDIT_ASK, "退出编辑并放弃本次修改？", "退出編輯並捨棄這次修改？", "Discard changes and leave the editor?",
  "今回の変更を破棄して編集を終了しますか？", "변경 사항을 버리고 편집을 종료할까요?",
  "Abandonner les modifications et quitter la retouche ?", "Änderungen verwerfen und den Editor schließen?",
  "¿Descartar los cambios y salir del editor?")
X(H_CAPTURE, "截屏:", "截圖:", "Capture:", "キャプチャ:", "캡처:", "Capturer :", "Aufnehmen:", "Capturar:")
X(H_COPY,
  "截屏并自动复制:", "截圖並自動複製:", "Capture and copy:", "キャプチャしてコピー:", "캡처 후 자동 복사:",
  "Capturer et copier :", "Aufnahme kopieren:", "Capturar y copiar:")
X(H_QUICK, "快速截屏:", "快速截圖:", "Quick capture:", "クイック撮影:", "빠른 캡처:", "Capture rapide :", "Schnellaufnahme:",
  "Captura rápida:")
X(H_PIN, "贴图:", "貼圖:", "Pin:", "ピン留め:", "고정:", "Épingler :", "Anheften:", "Fijar:")
X(H_TOGGLE,
  "隐藏/显示所有贴图:", "隱藏/顯示所有貼圖:", "Hide/show pins:", "ピン表示切替:", "고정 표시/숨김:",
  "Masquer/afficher :", "Pins ein/aus:", "Ocultar/mostrar:")
X(H_OCR, "识别文字:", "辨識文字:", "Read text:", "文字認識:", "텍스트 인식:", "Lire le texte :", "Text erkennen:", "Leer texto:")
X(H_OCRCOPY, "复制文字:", "複製文字:", "Copy text:", "文字コピー:", "텍스트 복사:", "Copier le texte :", "Text kopieren:",
  "Copiar texto:")
X(H_PICK, "取色器:", "取色器:", "Color picker:", "カラーピッカー:", "색상 추출:", "Pipette :", "Farbwähler:",
  "Cuentagotas:")
X(H_RECORD, "录屏:", "螢幕錄影:", "Screen recording:", "画面録画:", "화면 녹화:", "Filmer l'écran :",
  "Bildschirmaufnahme:", "Grabar pantalla:")
X(H_WINDOW, "快存当前窗口", "快存目前視窗", "Save active window", "現在の窓を保存", "활성 창 저장",
  "Sauver la fenêtre", "Aktives Fenster", "Guardar ventana")
X(H_LONG, "长截图", "長截圖", "Scrolling capture", "スクロールキャプチャ", "스크롤 캡처", "Capture défilante", "Scrollaufnahme", "Captura con desplazamiento")
X(H_HINT,
  "点击或按 Enter 录入，Esc 或 Backspace 清除。", "點選或按 Enter 輸入，Esc 或 Backspace 清除。",
  "Click or press Enter to record. Esc or Backspace clears the shortcut.",
  "クリックか Enter で入力。Esc または Backspace で解除。",
  "클릭 또는 Enter로 입력, Esc 또는 Backspace로 해제.",
  "Clic ou Entrée pour saisir. Échap ou Retour arrière efface le raccourci.",
  "Klick oder Eingabe zum Erfassen. Esc oder Rücktaste löscht die Belegung.",
  "Clic o Intro para grabar. Esc o Retroceso borra el atajo.")
X(H_FULLSCREEN,
  "全屏程序（如游戏）在前台时让出快捷键", "全螢幕程式（如遊戲）在前景時讓出快速鍵", "Leave the hotkeys to full-screen apps (like games)",
  "全画面のアプリ（ゲームなど）にホットキーを譲る", "전체 화면 앱(게임 등)에 단축키 양보",
  "Laisser les raccourcis aux applis plein écran (jeux…)", "Vollbild-Apps (z. B. Spielen) die Tastenkürzel überlassen",
  "Ceder los atajos en pantalla completa (juegos, etc.)")
X(H_APPS,
  "让出快捷键的程序:", "讓出快速鍵的程式:", "Leave the hotkeys to:", "ホットキーを譲るアプリ:", "단축키를 양보할 앱:",
  "Laisser les raccourcis à :", "Tastenkürzel überlassen:", "Ceder los atajos a:")
X(H_APPS_BTN, "管理", "管理", "Manage", "管理", "관리", "Gérer", "Verwalten", "Gestionar")
/* the window that lists them, and the one that takes them as text */
X(APPS_TITLE,
  "让出快捷键的程序", "讓出快速鍵的程式", "Apps the hotkeys are left to", "ホットキーを譲るアプリ",
  "단축키를 양보할 앱", "Applis auxquelles laisser les raccourcis", "Apps, denen die Tastenkürzel überlassen werden",
  "Apps a las que ceder los atajos")
X(APPS_NEW, "新建(&N)", "新增(&N)", "&New", "新規(&N)", "새로 만들기(&N)", "&Nouveau", "&Neu", "&Nuevo")
X(APPS_EDIT, "编辑(&E)", "編輯(&E)", "&Edit", "編集(&E)", "편집(&E)", "&Modifier", "&Bearbeiten", "&Editar")
X(APPS_BROWSE, "浏览(&B)…", "瀏覽(&B)…", "&Browse…", "参照(&B)…", "찾아보기(&B)…", "Pa&rcourir…", "Durc&hsuchen…",
  "E&xaminar…")
X(APPS_DELETE, "删除(&D)", "刪除(&D)", "&Delete", "削除(&D)", "삭제(&D)", "&Supprimer", "&Löschen", "E&liminar")
X(APPS_TEXT, "编辑文本(&T)…", "編輯文字(&T)…", "Edit &text…", "テキストを編集(&T)…", "텍스트 편집(&T)…",
  "Modifier le &texte…", "&Text bearbeiten…", "Editar &texto…")
X(APPS_TEXT_LABEL,
  "程序的文件名，用 | 隔开:", "程式的檔案名稱，以 | 隔開:", "File names of the apps, with | between them:",
  "アプリのファイル名（| で区切る）:", "앱 파일 이름 (|로 구분):", "Noms de fichier des applis, séparés par | :",
  "Dateinamen der Apps, getrennt durch |:", "Nombres de archivo de las apps, separados por |:")
X(APPS_FILTER, "程序 (*.exe)", "程式 (*.exe)", "Programs (*.exe)", "プログラム (*.exe)", "프로그램 (*.exe)",
  "Programmes (*.exe)", "Programme (*.exe)", "Programas (*.exe)")
X(H_BUILTIN, "内置快捷键", "內建快速鍵", "Shortcuts", "ショートカット", "단축키 목록", "Aide-mémoire",
  "Tastenkürzel", "Ver atajos")
X(OK_BTN, "确定", "確定", "OK", "OK", "확인", "OK", "OK", "Aceptar")
X(U_VERSION,
  "当前版本：%s", "目前版本：%s", "Version %s", "現在のバージョン：%s", "현재 버전: %s", "Version %s",
  "Version %s", "Versión %s")
X(U_CHECK_BTN, "检查更新", "檢查更新", "Check now", "更新を確認", "지금 확인", "Rechercher", "Jetzt suchen",
  "Buscar")
X(U_INSTALL_BTN, "立即更新", "立即更新", "Update now", "今すぐ更新", "지금 업데이트", "Mettre à jour",
  "Aktualisieren", "Actualizar")
X(U_AUTO,
  "自动检查更新", "自動檢查更新", "Check for updates automatically", "自動で更新を確認", "업데이트 자동 확인",
  "Recherche automatique", "Automatisch nach Updates suchen", "Buscar automáticamente")
X(U_HINT,
  "只向 GitHub 查询最新版本号，不上传任何数据。", "只向 GitHub 查詢最新版本號，不上傳任何資料。",
  "Only asks GitHub for the latest version. Nothing is uploaded.",
  "GitHub に最新バージョンを問い合わせるだけで、データは送信しません。",
  "GitHub에서 최신 버전만 확인하며 데이터는 보내지 않습니다.",
  "Demande seulement la dernière version à GitHub. Rien n'est envoyé.",
  "Fragt bei GitHub nur die neueste Version ab. Es wird nichts hochgeladen.",
  "Solo consulta en GitHub la última versión. No se envía nada.")
X(A_LICENSE,
  "开源许可：AGPL-3.0", "開源授權：AGPL-3.0", "License: AGPL-3.0", "ライセンス：AGPL-3.0", "라이선스: AGPL-3.0",
  "Licence : AGPL-3.0", "Lizenz: AGPL-3.0", "Licencia: AGPL-3.0")
X(HKF_PRESS, "按下快捷键", "按下快速鍵", "Press the keys", "キーを押してください", "단축키를 누르세요",
  "Tapez le raccourci", "Tasten drücken", "Pulsa las teclas")
/* the shortcut list: three groups, then what each row does and its keys */
X(SC_G_CAPTURE, "截图", "截圖", "Capture", "キャプチャ", "캡처", "Capture", "Aufnahme", "Captura")
X(SC_G_PIN, "贴图", "貼圖", "Pins", "ピン留め", "고정", "Épingles", "Pins", "Fijadas")
X(SC_G_TIPS, "小技巧", "小技巧", "Tips", "ヒント", "팁", "Astuces", "Tipps", "Trucos")
X(SC_START, "开始截图", "開始截圖", "Start a capture", "キャプチャ開始", "캡처 시작", "Lancer une capture",
  "Aufnahme starten", "Capturar")
X(SC_COPY_HK,
  "截屏并自动复制", "截圖並自動複製", "Capture and copy", "キャプチャしてコピー", "캡처 후 자동 복사",
  "Capturer et copier", "Aufnehmen & kopieren", "Capturar y copiar")
X(SC_QUICK,
  "全屏截图并保存", "全螢幕截圖並儲存", "Save the whole screen", "全画面を保存", "전체 화면 저장",
  "Enregistrer tout l'écran", "Ganzen Bildschirm speichern", "Guardar toda la pantalla")
X(SC_WINDOW,
  "选中整个窗口", "選取整個視窗", "Select a whole window", "ウィンドウ全体を選択", "창 전체 선택",
  "Sélectionner une fenêtre", "Ganzes Fenster wählen", "Seleccionar una ventana")
X(SC_COPY, "复制", "複製", "Copy", "コピー", "복사", "Copier", "Kopieren", "Copiar")
X(SC_SAVE, "保存", "儲存", "Save", "保存", "저장", "Enregistrer", "Speichern", "Guardar")
X(SC_PIN, "贴到屏幕", "貼到螢幕", "Pin to the screen", "画面にピン留め", "화면에 고정", "Épingler à l'écran",
  "Anheften", "Fijar en pantalla")
X(SC_OCR, "识别文字", "辨識文字", "Recognize text", "文字を読み取る", "텍스트 인식", "Reconnaître le texte", "Text erkennen",
  "Reconocer texto")
X(SC_LONG, "长截图", "長截圖", "Scrolling capture", "スクロールキャプチャ", "스크롤 캡처", "Capture défilante", "Scrollaufnahme",
  "Captura con desplazamiento")
X(SC_REC, "录屏", "螢幕錄影", "Screen recording", "画面録画", "화면 녹화", "Enregistrement d'écran",
  "Bildschirmaufnahme", "Grabar pantalla")
X(SC_GIF, "录制 GIF", "錄製 GIF", "Record GIF", "GIF 録画", "GIF 녹화", "Enregistrer en GIF",
  "GIF aufnehmen", "Grabar GIF")
X(SC_CANCEL, "退出", "取消", "Cancel", "キャンセル", "취소", "Quitter", "Abbrechen", "Cancelar")
X(SC_UNDO, "撤销", "復原", "Undo", "元に戻す", "실행 취소", "Annuler", "Rückgängig", "Deshacer")
X(SC_PIN_CLIP,
  "把剪贴板贴出来", "把剪貼簿貼出來", "Pin the clipboard", "クリップボードをピン留め", "클립보드 내용 고정",
  "Épingler le presse-papiers", "Zwischenablage anheften", "Fijar el portapapeles")
X(SC_ZOOM, "放大缩小", "縮放", "Zoom", "拡大縮小", "확대/축소", "Zoom", "Zoomen", "Zoom")
X(SC_OPACITY, "调透明度", "調整透明度", "Opacity", "不透明度", "불투명도", "Opacité", "Deckkraft", "Opacidad")
X(SC_CLOSE, "关掉", "關閉", "Close", "閉じる", "닫기", "Fermer", "Schließen", "Cerrar")
X(SC_GROW,
  "选大一点 / 小一点", "選大一點 / 小一點", "Bigger / smaller area", "範囲を広く / 狭く", "영역 넓게 / 좁게",
  "Zone plus grande / petite", "Bereich größer / kleiner", "Zona mayor / menor")
X(SC_NUDGE, "挪一个像素", "移動一個像素", "Move by one pixel", "1 ピクセル移動", "1픽셀 이동",
  "Déplacer d'un pixel", "Um 1 Pixel verschieben", "Mover un píxel")
X(SC_NUDGE10, "挪十个像素", "移動十個像素", "Move by ten pixels", "10 ピクセル移動", "10픽셀 이동",
  "Déplacer de dix pixels", "Um 10 Pixel verschieben", "Mover diez píxeles")
X(SC_COLOR, "取颜色", "取色", "Pick a color", "色を取得", "색상 추출", "Prélever une couleur", "Farbe kopieren",
  "Copiar el color")
X(SC_SIZE, "选区位置和大小", "選取範圍位置和大小", "Selection position and size", "選択範囲の位置とサイズ",
  "선택 영역 위치와 크기", "Position et taille de la sélection", "Position und Größe der Auswahl",
  "Posición y tamaño de la selección")
X(SZ_POS, "位置", "位置", "Position", "位置", "위치", "Position", "Position", "Posición")
X(SZ_SIZE, "大小", "大小", "Size", "サイズ", "크기", "Taille", "Größe", "Tamaño")
X(SZ_PRESET, "预设", "預設", "Preset", "プリセット", "프리셋", "Préréglage", "Vorgabe", "Predefinido")
X(SC_PICKER, "打开取色器", "開啟取色器", "Open the color picker", "カラーピッカーを開く", "색상 추출 열기",
  "Ouvrir la pipette", "Farbwähler öffnen", "Abrir el cuentagotas")
X(K_CLICK, "单击", "點一下", "Click", "クリック", "클릭", "Clic", "Klick", "Clic")
X(K_ENTER_DBL,
  "Enter 或 双击", "Enter 或 點兩下", "Enter or double-click", "Enter またはダブルクリック", "Enter 또는 더블클릭",
  "Enter ou double-clic", "Enter oder Doppelklick", "Enter o doble clic")
X(K_WHEEL, "滚轮", "滾輪", "Wheel", "ホイール", "휠", "Molette", "Mausrad", "Rueda")
X(K_CTRL_WHEEL, "Ctrl+滚轮", "Ctrl+滾輪", "Ctrl+Wheel", "Ctrl+ホイール", "Ctrl+휠", "Ctrl+Molette", "Ctrl+Mausrad",
  "Ctrl+Rueda")
X(K_DBL_ESC,
  "双击 或 Esc", "點兩下 或 Esc", "Double-click or Esc", "ダブルクリックまたは Esc", "더블클릭 또는 Esc",
  "Double-clic ou Esc", "Doppelklick oder Esc", "Doble clic o Esc")
X(K_WHEEL_CAP,
  "截图时滚轮", "截圖時滾輪", "Wheel while capturing", "キャプチャ中にホイール", "캡처 중 휠",
  "Molette pendant la capture", "Mausrad bei der Aufnahme", "Rueda al capturar")
X(K_ARROWS, "方向键、W A S D", "方向鍵、W A S D", "Arrow keys, W A S D", "矢印キー、W A S D", "방향키, W A S D",
  "Flèches, W A S D", "Pfeiltasten, W A S D", "Flechas, W A S D")
X(K_SHIFT_SAME, "同时按住 Shift", "同時按住 Shift", "The same with Shift", "Shift を押しながら", "Shift를 누른 채",
  "Les mêmes avec Shift", "Dieselben mit Shift", "Las mismas con Shift")
X(K_C_CAP,
  "截图时按 C", "截圖時按 C", "C while capturing", "キャプチャ中に C", "캡처 중 C", "C pendant la capture",
  "C bei der Aufnahme", "C al capturar")
X(SC_UNSET, "（未设置）", "（未設定）", "(none)", "（未設定）", "(없음)", "(aucun)", "(nicht belegt)",
  "(sin asignar)")
/* the update page's status line */
X(U_CHECKING, "正在检查...", "正在檢查...", "Checking...", "確認中...", "확인 중...", "Recherche...",
  "Suche läuft...", "Buscando...")
X(U_CHECK_FAILED, "检查失败。", "檢查失敗。", "Check failed.", "確認に失敗しました。", "확인 실패.",
  "Échec de la recherche.", "Suche fehlgeschlagen.", "Error al buscar.")
X(U_NEWER,
  "有新版本：%s", "有新版本：%s", "New version: %s", "新バージョン：%s", "새 버전: %s",
  "Nouvelle version : %s", "Neue Version: %s", "Nueva versión: %s")
X(U_LATEST,
  "已是最新版本。", "已是最新版本。", "You're up to date.", "最新バージョンです。", "최신 버전입니다.",
  "Vous êtes à jour.", "Alles aktuell.", "Estás al día.")
X(U_NONE,
  "还没有发布的版本。", "還沒有發布的版本。", "No release yet.", "まだリリースがありません。",
  "아직 공개된 버전이 없습니다.", "Aucune version publiée.", "Noch keine Version veröffentlicht.",
  "Aún no hay versiones.")
X(U_NET_FAILED,
  "检查失败，请检查网络。", "檢查失敗，請確認網路。", "Check failed. Is the network up?",
  "確認に失敗。接続を確認してください。", "확인 실패. 네트워크를 확인하세요.", "Échec. Vérifiez le réseau.",
  "Fehlgeschlagen. Netzwerk prüfen.", "Error. Revisa la conexión.")
X(U_CONFIRM,
  "更新时 SnapRail 会重新启动，屏幕上的贴图会关掉。\n要继续吗？",
  "更新時 SnapRail 會重新啟動，螢幕上的貼圖會關掉。\n要繼續嗎？",
  "Updating restarts SnapRail and closes the pins on screen.\nContinue?",
  "更新すると SnapRail が再起動し、画面上のピンは閉じられます。\n続けますか？",
  "업데이트하면 SnapRail가 다시 시작되고 화면의 고정 이미지가 닫힙니다.\n계속할까요?",
  "La mise à jour relance SnapRail et ferme les épingles à l'écran.\nContinuer ?",
  "Das Update startet SnapRail neu und schließt die Pins auf dem Bildschirm.\nFortfahren?",
  "Al actualizar, SnapRail se reinicia y se cierran las imágenes fijadas.\n¿Continuar?")
X(U_DOWNLOADING, "正在下载...", "正在下載...", "Downloading...", "ダウンロード中...", "다운로드 중...",
  "Téléchargement...", "Download läuft...", "Descargando...")
X(U_DOWNLOAD_PCT,
  "正在下载... %d%%", "正在下載... %d%%", "Downloading... %d%%", "ダウンロード中... %d%%", "다운로드 중... %d%%",
  "Téléchargement... %d%%", "Download läuft... %d%%", "Descargando... %d%%")
X(U_DOWNLOAD_FAILED,
  "下载失败，请稍后再试。", "下載失敗，請稍後再試。", "Download failed. Try again later.",
  "ダウンロード失敗。後でお試しください。", "다운로드 실패. 나중에 다시 시도하세요.",
  "Échec. Réessayez plus tard.", "Fehlgeschlagen. Später erneut versuchen.", "Error. Inténtalo más tarde.")
X(U_INSTALLING, "正在安装...", "正在安裝...", "Installing...", "インストール中...", "설치 중...",
  "Installation...", "Installation läuft...", "Instalando...")
X(U_INSTALL_FAILED,
  "安装失败。", "安裝失敗。", "Install failed.", "インストールに失敗しました。", "설치 실패.",
  "Échec de l'installation.", "Installation fehlgeschlagen.", "Error al instalar.")
X(U_OPEN_FAILED,
  "无法打开下载页面。", "無法開啟下載頁面。", "Could not open the download page.", "ダウンロードページを開けませんでした。",
  "다운로드 페이지를 열 수 없습니다.", "Impossible d'ouvrir la page de téléchargement.", "Die Downloadseite lässt sich nicht öffnen.",
  "No se pudo abrir la página de descarga.")
X(UPD_PORTABLE,
  "便携版需手动替换程序。下载对应的便携包：%s", "便攜版需手動替換程式。下載對應的便攜包：%s",
  "Portable builds need a manual replacement. Download the matching package: %s",
  "ポータブル版は手動で置き換えてください。対応するパッケージをダウンロード：%s",
  "포터블 버전은 직접 교체해야 합니다. 맞는 패키지 다운로드: %s",
  "La version portable doit être remplacée manuellement. Téléchargez le paquet correspondant : %s",
  "Portable-Versionen müssen manuell ersetzt werden. Passendes Paket herunterladen: %s",
  "Las versiones portátiles deben sustituirse manualmente. Descarga el paquete correspondiente: %s")
X(AUTOSTART_ADD_FAILED,
  "无法创建开机启动快捷方式。", "無法建立開機啟動捷徑。", "Cannot create the startup shortcut.",
  "スタートアップのショートカットを作成できません。", "시작 프로그램 바로 가기를 만들 수 없습니다.",
  "Impossible de créer le raccourci de démarrage.", "Die Autostart-Verknüpfung lässt sich nicht anlegen.",
  "No se puede crear el acceso directo de inicio.")
X(AUTOSTART_DEL_FAILED,
  "无法删除开机启动快捷方式。", "無法刪除開機啟動捷徑。", "Cannot remove the startup shortcut.",
  "スタートアップのショートカットを削除できません。", "시작 프로그램 바로 가기를 삭제할 수 없습니다.",
  "Impossible de supprimer le raccourci de démarrage.", "Die Autostart-Verknüpfung lässt sich nicht löschen.",
  "No se puede quitar el acceso directo de inicio.")

/* ---- uninstall (uninstall.c); the title is also the Start menu shortcut's name ---- */
X(UNINST_TITLE,
  "卸载 SnapRail", "解除安裝 SnapRail", "Uninstall SnapRail", "SnapRail のアンインストール", "SnapRail 제거",
  "Désinstaller SnapRail", "SnapRail deinstallieren", "Desinstalar SnapRail")
X(UNINST_CONFIRM,
  "要卸载 SnapRail 吗？\n程序、设置和快捷方式都会删除。", "要解除安裝 SnapRail 嗎？\n程式、設定和捷徑都會刪除。",
  "Uninstall SnapRail?\nThe program, its settings and shortcuts will be removed.",
  "SnapRail をアンインストールしますか？\nプログラム、設定、ショートカットが削除されます。",
  "SnapRail를 제거할까요?\n프로그램, 설정, 바로 가기가 모두 삭제됩니다.",
  "Désinstaller SnapRail ?\nLe programme, ses réglages et ses raccourcis seront supprimés.",
  "SnapRail deinstallieren?\nProgramm, Einstellungen und Verknüpfungen werden entfernt.",
  "¿Desinstalar SnapRail?\nSe eliminarán el programa, sus ajustes y sus accesos directos.")
X(UNINST_DONE,
  "SnapRail 已卸载。", "SnapRail 已解除安裝。", "SnapRail was uninstalled.",
  "SnapRail をアンインストールしました。", "SnapRail가 제거되었습니다.", "SnapRail a été désinstallé.",
  "SnapRail wurde deinstalliert.", "SnapRail se ha desinstalado.")
X(UNINST_FAILED,
  "卸载未完成。部分文件无法删除。", "解除安裝未完成。部分檔案無法刪除。",
  "Uninstall incomplete. Some files could not be removed.",
  "アンインストールは完了していません。一部のファイルを削除できませんでした。",
  "제거가 완료되지 않았습니다. 일부 파일을 삭제하지 못했습니다.",
  "Désinstallation incomplète. Certains fichiers n'ont pas pu être supprimés.",
  "Deinstallation unvollständig. Einige Dateien konnten nicht entfernt werden.",
  "Desinstalación incompleta. No se pudieron eliminar algunos archivos.")

/* ---- the comments at the top of SnapRail.ini (config.c) ---- */
X(INI_1,
  "; SnapRail 设置（删除本文件即恢复默认）\r\n", "; SnapRail 設定（刪除本檔案即還原預設值）\r\n",
  "; SnapRail settings (delete this file to reset them)\r\n",
  "; SnapRail の設定（このファイルを削除すると既定に戻ります）\r\n",
  "; SnapRail 설정 (이 파일을 지우면 기본값으로 돌아갑니다)\r\n",
  "; Réglages de SnapRail (supprimez ce fichier pour les réinitialiser)\r\n",
  "; SnapRail-Einstellungen (Datei löschen setzt sie zurück)\r\n",
  "; Ajustes de SnapRail (borra este archivo para restablecerlos)\r\n")
X(INI_2,
  "; 热键写法：F1、Ctrl+Alt+A、Shift+PrtSc，none 表示不用\r\n",
  "; 快速鍵寫法：F1、Ctrl+Alt+A、Shift+PrtSc，none 表示不用\r\n",
  "; hotkeys: F1, Ctrl+Alt+A, Shift+PrtSc, or none\r\n",
  "; ホットキーの書き方：F1、Ctrl+Alt+A、Shift+PrtSc、使わないときは none\r\n",
  "; 단축키 형식: F1, Ctrl+Alt+A, Shift+PrtSc, 사용하지 않으면 none\r\n",
  "; raccourcis : F1, Ctrl+Alt+A, Shift+PrtSc, ou none\r\n",
  "; Tastenkürzel: F1, Ctrl+Alt+A, Shift+PrtSc oder none\r\n",
  "; atajos: F1, Ctrl+Alt+A, Shift+PrtSc, o none\r\n")
X(INI_3,
  "; capture：dxgi 最快，gdi 最省内存\r\n", "; capture：dxgi 最快，gdi 最省記憶體\r\n",
  "; capture: dxgi is the fastest, gdi uses the least memory\r\n", "; capture：dxgi は最速、gdi は省メモリ\r\n",
  "; capture: dxgi가 가장 빠르고 gdi가 메모리를 가장 적게 씁니다\r\n",
  "; capture : dxgi est le plus rapide, gdi le plus économe en mémoire\r\n",
  "; capture: dxgi ist am schnellsten, gdi braucht am wenigsten Speicher\r\n",
  "; capture: dxgi es el más rápido, gdi el que menos memoria usa\r\n")

/* ---- the capture overlay (ov_*.S) ---- */
/* tool bar tooltips: the tools in the order of the buttons */
X(TIP_TOOL1, "矩形  Ctrl+1", "矩形  Ctrl+1", "Rectangle  Ctrl+1", "四角形  Ctrl+1", "사각형  Ctrl+1",
  "Rectangle  Ctrl+1", "Rechteck  Ctrl+1", "Rectángulo  Ctrl+1")
X(TIP_TOOL2, "椭圆  Ctrl+2", "橢圓  Ctrl+2", "Ellipse  Ctrl+2", "楕円  Ctrl+2", "타원  Ctrl+2", "Ellipse  Ctrl+2",
  "Ellipse  Ctrl+2", "Elipse  Ctrl+2")
X(TIP_TOOL3, "直线  Ctrl+3", "直線  Ctrl+3", "Line  Ctrl+3", "直線  Ctrl+3", "직선  Ctrl+3", "Ligne  Ctrl+3",
  "Linie  Ctrl+3", "Línea  Ctrl+3")
X(TIP_TOOL4, "箭头  Ctrl+4", "箭頭  Ctrl+4", "Arrow  Ctrl+4", "矢印  Ctrl+4", "화살표  Ctrl+4", "Flèche  Ctrl+4",
  "Pfeil  Ctrl+4", "Flecha  Ctrl+4")
X(TIP_TOOL5, "画笔  Ctrl+5", "畫筆  Ctrl+5", "Pen  Ctrl+5", "ペン  Ctrl+5", "펜  Ctrl+5", "Crayon  Ctrl+5",
  "Stift  Ctrl+5", "Lápiz  Ctrl+5")
X(TIP_TOOL6, "记号笔  Ctrl+6", "螢光筆  Ctrl+6", "Marker  Ctrl+6", "マーカー  Ctrl+6", "형광펜  Ctrl+6",
  "Surligneur  Ctrl+6", "Textmarker  Ctrl+6", "Resaltador  Ctrl+6")
X(TIP_TOOL7, "马赛克  Ctrl+7", "馬賽克  Ctrl+7", "Mosaic  Ctrl+7", "モザイク  Ctrl+7", "모자이크  Ctrl+7",
  "Mosaïque  Ctrl+7", "Verpixeln  Ctrl+7", "Mosaico  Ctrl+7")
X(TIP_TOOL8, "文字  Ctrl+8", "文字  Ctrl+8", "Text  Ctrl+8", "テキスト  Ctrl+8", "텍스트  Ctrl+8", "Texte  Ctrl+8",
  "Text  Ctrl+8", "Texto  Ctrl+8")
X(TIP_TOOL9, "序号  Ctrl+9", "序號  Ctrl+9", "Number  Ctrl+9", "番号  Ctrl+9", "번호  Ctrl+9", "Numéro  Ctrl+9",
  "Nummer  Ctrl+9", "Número  Ctrl+9")
X(TIP_TOOL10, "聚光灯", "聚光燈", "Spotlight", "スポットライト", "스포트라이트", "Projecteur", "Spotlight", "Foco")
X(TIP_TOOL11, "放大镜", "放大鏡", "Magnifier", "拡大鏡", "돋보기", "Loupe", "Lupe", "Lupa")
X(TIP_TOOL12, "五角星", "五角星", "Star", "星形", "별", "Étoile", "Stern", "Estrella")
X(TIP_UNDO, "撤销  Ctrl+Z", "復原  Ctrl+Z", "Undo  Ctrl+Z", "元に戻す  Ctrl+Z", "실행 취소  Ctrl+Z",
  "Annuler  Ctrl+Z", "Rückgängig  Ctrl+Z", "Deshacer  Ctrl+Z")
X(TIP_REDO, "重做  Ctrl+Y", "重做  Ctrl+Y", "Redo  Ctrl+Y", "やり直し  Ctrl+Y", "다시 실행  Ctrl+Y",
  "Rétablir  Ctrl+Y", "Wiederholen  Ctrl+Y", "Rehacer  Ctrl+Y")
X(TIP_PIN,
  "贴到屏幕  Ctrl+T / F3", "貼到螢幕  Ctrl+T / F3", "Pin to the screen  Ctrl+T / F3", "画面にピン留め  Ctrl+T / F3",
  "화면에 고정  Ctrl+T / F3", "Épingler à l'écran  Ctrl+T / F3", "Anheften  Ctrl+T / F3",
  "Fijar en pantalla  Ctrl+T / F3")
X(TIP_SAVE, "保存  Ctrl+S", "儲存  Ctrl+S", "Save  Ctrl+S", "保存  Ctrl+S", "저장  Ctrl+S", "Enregistrer  Ctrl+S",
  "Speichern  Ctrl+S", "Guardar  Ctrl+S")
X(TIP_QUIT, "退出  Esc", "取消  Esc", "Cancel  Esc", "キャンセル  Esc", "취소  Esc", "Quitter  Esc", "Abbrechen  Esc",
  "Cancelar  Esc")
X(TIP_COPY,
  "复制  Enter / Ctrl+C", "複製  Enter / Ctrl+C", "Copy  Enter / Ctrl+C", "コピー  Enter / Ctrl+C",
  "복사  Enter / Ctrl+C", "Copier  Enter / Ctrl+C", "Kopieren  Enter / Ctrl+C", "Copiar  Enter / Ctrl+C")
X(TIP_OCR,
  "识别文字  Ctrl+O", "辨識文字  Ctrl+O", "Recognize text  Ctrl+O", "文字を読み取る  Ctrl+O", "텍스트 인식  Ctrl+O",
  "Reconnaître le texte  Ctrl+O", "Text erkennen  Ctrl+O", "Reconocer texto  Ctrl+O")
X(TIP_OCRCOPY, "复制文字  Ctrl+Shift+C", "複製文字  Ctrl+Shift+C", "Copy text  Ctrl+Shift+C", "テキストをコピー  Ctrl+Shift+C",
  "텍스트 복사  Ctrl+Shift+C", "Copier le texte  Ctrl+Shift+C", "Text kopieren  Ctrl+Shift+C",
  "Copiar texto  Ctrl+Shift+C")
X(TIP_LONG, "长截图  Ctrl+L", "長截圖  Ctrl+L", "Scrolling capture  Ctrl+L", "スクロールキャプチャ  Ctrl+L", "스크롤 캡처  Ctrl+L",
  "Capture défilante  Ctrl+L", "Scrollaufnahme  Ctrl+L", "Captura con desplazamiento  Ctrl+L")
X(TIP_QR, "识别二维码  Ctrl+Q", "辨識 QR Code  Ctrl+Q", "Read QR code  Ctrl+Q", "QRコードを読み取る  Ctrl+Q", "QR 코드 인식  Ctrl+Q",
  "Lire le QR code  Ctrl+Q", "QR-Code lesen  Ctrl+Q", "Leer código QR  Ctrl+Q")
X(TIP_FORMULA, "识别公式并复制 LaTeX", "辨識公式並複製 LaTeX", "Recognize formula and copy LaTeX", "数式を認識して LaTeX をコピー", "수식을 인식해 LaTeX 복사", "Reconnaître la formule et copier le LaTeX", "Formel erkennen und LaTeX kopieren", "Reconocer fórmula y copiar LaTeX")
X(TIP_FORMULA_PREVIEW, "预览公式", "預覽公式", "Preview formula", "数式をプレビュー", "수식 미리 보기", "Aperçu de la formule", "Formelvorschau", "Vista previa de fórmula")
X(F_PREVIEW_ERROR, "无法渲染公式预览。请检查公式内容。", "無法繪製公式預覽。請檢查公式內容。", "Could not render the formula preview. Check the formula contents.", "数式プレビューを描画できません。数式の内容を確認してください。", "수식 미리 보기를 렌더링할 수 없습니다. 수식 내용을 확인하세요.", "Impossible d’afficher l’aperçu de la formule. Vérifiez son contenu.", "Die Formelvorschau konnte nicht gerendert werden. Prüfen Sie den Formelinhalt.", "No se pudo representar la vista previa de la fórmula. Comprueba su contenido.")
X(QR_NO_CODE, "选区里没有可识别的二维码。", "選取範圍內沒有可辨識的 QR Code。", "No readable QR code in the selection.",
  "選択範囲に読み取れるQRコードがありません。", "선택 영역에서 읽을 수 있는 QR 코드가 없습니다.",
  "Aucun QR code lisible dans la sélection.", "Kein lesbarer QR-Code in der Auswahl.", "No hay un código QR legible en la selección.")
X(QR_ERROR, "二维码识别失败，或结果太长。", "QR Code 辨識失敗，或結果太長。", "QR reading failed or the result is too long.",
  "QRコードを読み取れないか、結果が長すぎます。", "QR 코드를 읽지 못했거나 결과가 너무 깁니다.",
  "Échec de lecture ou résultat trop long.", "QR-Code-Lesen fehlgeschlagen oder Ergebnis zu lang.", "Falló la lectura o el resultado es demasiado largo.")
X(QR_TITLE, "二维码内容", "QR Code 內容", "QR code contents", "QRコードの内容", "QR 코드 내용",
  "Contenu du QR code", "QR-Code-Inhalt", "Contenido del código QR")
X(QR_OPEN_URL, "识别到网址，是否在浏览器中打开？\n\n%s", "辨識到網址，是否在瀏覽器中開啟？\n\n%s",
  "A web address was found. Open it in your browser?\n\n%s", "ウェブアドレスを検出しました。ブラウザーで開きますか？\n\n%s",
  "웹 주소를 찾았습니다. 브라우저에서 열까요?\n\n%s", "Adresse web détectée. L’ouvrir dans le navigateur ?\n\n%s",
  "Webadresse erkannt. Im Browser öffnen?\n\n%s", "Se encontró una dirección web. ¿Abrirla en el navegador?\n\n%s")
X(QR_OPEN_FAILED, "无法启动默认浏览器。", "無法啟動預設瀏覽器。", "Could not launch the default browser.",
  "既定のブラウザーを起動できませんでした。", "기본 브라우저를 실행할 수 없습니다.",
  "Impossible de démarrer le navigateur par défaut.", "Der Standardbrowser konnte nicht gestartet werden.",
  "No se pudo iniciar el navegador predeterminado.")
/* in the property bar, but two of the commands (B_FRONT and B_BACK follow B_LONG) */
X(TIP_FRONT, "置于顶层", "移到最上層", "Bring to front", "最前面へ移動", "맨 앞으로 가져오기", "Mettre au premier plan",
  "In den Vordergrund", "Traer al frente")
X(TIP_BACK, "置于底层", "移到最下層", "Send to back", "最背面へ移動", "맨 뒤로 보내기", "Mettre à l'arrière-plan",
  "In den Hintergrund", "Enviar al fondo")
X(TIP_REC, "录屏  Ctrl+Shift+R", "螢幕錄影  Ctrl+Shift+R", "Record  Ctrl+Shift+R", "画面録画  Ctrl+Shift+R", "화면 녹화  Ctrl+Shift+R",
  "Enregistrer l'écran  Ctrl+Shift+R", "Bildschirm aufnehmen  Ctrl+Shift+R", "Grabar pantalla  Ctrl+Shift+R")
X(TIP_GIF, "录制 GIF  Ctrl+Shift+G", "錄製 GIF  Ctrl+Shift+G", "Record GIF  Ctrl+Shift+G", "GIF 録画  Ctrl+Shift+G", "GIF 녹화  Ctrl+Shift+G",
  "Enregistrer en GIF  Ctrl+Shift+G", "GIF aufnehmen  Ctrl+Shift+G", "Grabar GIF  Ctrl+Shift+G")
/* the three sizes */
X(TIP_SIZE0, "细  (滚轮调节)", "細  (滾輪調整)", "Thin  (wheel to change)", "細い  (ホイールで調整)",
  "가늘게  (휠로 조절)", "Fin  (molette pour changer)", "Dünn  (Mausrad zum Ändern)", "Fino  (rueda para cambiar)")
X(TIP_SIZE1, "中  (滚轮调节)", "中  (滾輪調整)", "Medium  (wheel to change)", "普通  (ホイールで調整)",
  "보통  (휠로 조절)", "Moyen  (molette pour changer)", "Mittel  (Mausrad zum Ändern)",
  "Medio  (rueda para cambiar)")
X(TIP_SIZE2, "粗  (滚轮调节)", "粗  (滾輪調整)", "Thick  (wheel to change)", "太い  (ホイールで調整)",
  "굵게  (휠로 조절)", "Épais  (molette pour changer)", "Dick  (Mausrad zum Ändern)",
  "Grueso  (rueda para cambiar)")
/* the magnifier's three sizes: its factors, the same in every language */
X(LENS_SPACE_SHORT, "空间不足", "空間不足", "No room", "空きなし", "공간 부족", "Pas de place", "Kein Platz", "Sin espacio")
X(LENS_SPACE, "放大图空间不足", "放大圖空間不足", "No room for magnified view", "拡大表示のスペースが足りません", "확대할 공간이 부족합니다", "Pas de place pour la loupe", "Kein Platz für die Lupe", "Sin espacio para la lupa")
X(COLOR_SLOT_TIP, "#%06X  右键改色", "#%06X  右鍵改色", "#%06X  Right-click to edit", "#%06X  右クリックで色を変更", "#%06X  우클릭으로 색 변경", "#%06X  Clic droit pour modifier", "#%06X  Rechtsklick zum Ändern", "#%06X  Clic derecho para editar")
X(COLOR_SAMPLE_NEEDS_SLOT, "先选择一个色格", "先選擇一個色格", "Select a swatch first", "先に色を選択してください", "먼저 색칸을 선택하세요", "Sélectionnez d’abord une case", "Zuerst ein Farbfeld wählen", "Selecciona primero una casilla")
X(COLOR_SAMPLE, "取色到当前色格（Esc 或右键取消）", "取色到目前色格（Esc 或右鍵取消）", "Pick for selected swatch (Esc or right-click to cancel)", "選択中の色に採取（Esc または右クリックで取消）", "선택한 색칸에 담기 (Esc 또는 우클릭으로 취소)", "Prélever pour la case choisie (Échap ou clic droit pour annuler)", "Farbe für gewähltes Feld aufnehmen (Esc oder Rechtsklick zum Abbrechen)", "Tomar color para la casilla elegida (Esc o clic derecho para cancelar)")
X(SHAPE_OUTLINE, "空心", "空心", "Outline", "枠線", "윤곽선", "Contour", "Umriss", "Contorno")
X(SHAPE_FILL, "实心填充", "實心填滿", "Solid fill", "塗りつぶし", "단색 채우기", "Remplissage uni", "Vollfüllung", "Relleno sólido")
X(SHAPE_BORDERED, "描边填充（选择描边颜色）", "外框填滿（選擇外框色彩）", "Fill with border (choose border color)", "枠線付き塗りつぶし（枠線の色を選択）", "테두리와 채우기 (테두리 색 선택)", "Remplissage avec contour (choisir sa couleur)", "Füllung mit Rand (Randfarbe wählen)", "Relleno con borde (elegir color del borde)")
X(MARKER_OPACITY, "荧光笔不透明度", "螢光筆不透明度", "Highlighter opacity", "蛍光ペンの不透明度", "형광펜 불투명도", "Opacité du surligneur", "Deckkraft des Textmarkers", "Opacidad del resaltador")
X(TEXT_BOLD_TIP, "粗体", "粗體", "Bold", "太字", "굵게", "Gras", "Fett", "Negrita")
X(TEXT_ITALIC_TIP, "斜体", "斜體", "Italic", "斜体", "기울임꼴", "Italique", "Kursiv", "Cursiva")
X(TEXT_SHADOW_TIP, "文字阴影", "文字陰影", "Text shadow", "文字の影", "텍스트 그림자", "Ombre du texte", "Textschatten", "Sombra de texto")
X(TOOL_OPTIONS, "选择工具", "選擇工具", "Choose tool", "ツールを選択", "도구 선택", "Choisir un outil", "Werkzeug wählen", "Elegir herramienta")
X(ARROW_TAPER, "渐细箭头", "漸細箭頭", "Tapered arrow", "先細りの矢印", "꼬리가 가늘어지는 화살표", "Flèche effilée", "Pfeil mit verjüngtem Schaft", "Flecha de grosor variable")
X(ARROW_EVEN, "等宽箭头", "等寬箭頭", "Uniform-width arrow", "軸が等幅の矢印", "일정한 굵기의 화살표", "Flèche à tige uniforme", "Pfeil mit gleichmäßigem Schaft", "Flecha de grosor uniforme")
X(STROKE_SOLID, "实线", "實線", "Solid line", "実線", "실선", "Trait continu", "Durchgezogene Linie", "Línea continua")
X(STROKE_DASH, "虚线", "虛線", "Dashed line", "破線", "파선", "Tirets", "Gestrichelte Linie", "Línea discontinua")
X(STROKE_DOT, "点线", "點線", "Dotted line", "点線", "점선", "Pointillés", "Gepunktete Linie", "Línea de puntos")
X(TIP_ZOOM2, "×2", "×2", "×2", "×2", "×2", "×2", "×2", "×2")
X(TIP_ZOOM3, "×3", "×3", "×3", "×3", "×3", "×3", "×3", "×3")
X(TIP_ZOOM4, "×4", "×4", "×4", "×4", "×4", "×4", "×4", "×4")
/* the eight colors in the order of the swatches */
X(COLOR_RED, "红色", "紅色", "Red", "赤", "빨강", "Rouge", "Rot", "Rojo")
X(COLOR_ORANGE, "橙色", "橙色", "Orange", "オレンジ", "주황", "Orange", "Orange", "Naranja")
X(COLOR_YELLOW, "黄色", "黃色", "Yellow", "黄", "노랑", "Jaune", "Gelb", "Amarillo")
X(COLOR_GREEN, "绿色", "綠色", "Green", "緑", "초록", "Vert", "Grün", "Verde")
X(COLOR_BLUE, "蓝色", "藍色", "Blue", "青", "파랑", "Bleu", "Blau", "Azul")
X(COLOR_PURPLE, "紫色", "紫色", "Purple", "紫", "보라", "Violet", "Violett", "Morado")
X(COLOR_BLACK, "黑色", "黑色", "Black", "黒", "검정", "Noir", "Schwarz", "Negro")
X(COLOR_WHITE, "白色", "白色", "White", "白", "흰색", "Blanc", "Weiß", "Blanco")
X(OV_SAVE_FAILED,
  "保存失败，请检查路径和权限。", "儲存失敗，請檢查路徑和權限。", "Save failed. Check the path and permissions.",
  "保存に失敗しました。パスと権限を確認してください。", "저장 실패. 경로와 권한을 확인하세요.",
  "Échec de l'enregistrement. Vérifiez le chemin et les droits.",
  "Speichern fehlgeschlagen. Pfad und Rechte prüfen.", "Error al guardar. Revisa la ruta y los permisos.")
X(REC_SAVED, "录屏已保存", "螢幕錄影已儲存", "Recording saved", "録画を保存しました", "녹화 저장됨",
  "Enregistrement sauvegardé", "Aufnahme gespeichert", "Grabación guardada")
X(REC_FAILED, "录屏失败", "螢幕錄影失敗", "Recording failed", "録画に失敗しました", "녹화 실패",
  "Échec de l'enregistrement", "Aufnahme fehlgeschlagen", "Error al grabar")
X(REC_INTERRUPTED, "录屏中断，已保存片段", "螢幕錄影中斷，已儲存片段",
  "Recording interrupted. Clip saved.", "録画が中断されました。ここまでを保存しました。",
  "녹화가 중단되어 지금까지의 영상을 저장했습니다.", "Enregistrement interrompu. Extrait enregistré.",
  "Aufnahme unterbrochen. Ausschnitt gespeichert.", "Grabación interrumpida. Se guardó el fragmento.")
X(REC_BUSY, "正在录屏，请先停止", "正在錄影，請先停止", "Recording is already in progress",
  "録画中です。先に停止してください", "녹화 중입니다. 먼저 중지하세요", "Un enregistrement est déjà en cours",
  "Eine Aufnahme läuft bereits", "Ya se está grabando")
X(REC_SAVING, "正在保存…", "正在儲存…", "Saving…", "保存中…", "저장 중…", "Enregistrement…",
  "Wird gespeichert…", "Guardando…")
X(REC_PAUSED, "已暂停", "已暫停", "Paused", "一時停止", "일시 정지", "En pause", "Pausiert", "En pausa")
X(REC_TRAY_PAUSE, "暂停录屏", "暫停錄影", "Pause recording", "録画を一時停止", "녹화 일시 정지",
  "Mettre l’enregistrement en pause", "Aufnahme pausieren", "Pausar la grabación")
X(REC_TRAY_RESUME, "继续录屏", "繼續錄影", "Resume recording", "録画を再開", "녹화 재개",
  "Reprendre l’enregistrement", "Aufnahme fortsetzen", "Reanudar la grabación")
X(REC_TRAY_END, "结束录屏", "結束錄影", "Stop recording", "録画を終了", "녹화 종료",
  "Arrêter l’enregistrement", "Aufnahme beenden", "Finalizar la grabación")
X(REC_START, "开始录制  Enter", "開始錄影  Enter", "Start  Enter", "録画開始  Enter", "녹화 시작  Enter",
  "Démarrer  Entrée", "Starten  Eingabe", "Iniciar  Intro")
X(REC_CANCEL, "取消  Esc", "取消  Esc", "Cancel  Esc", "キャンセル  Esc", "취소  Esc", "Annuler  Échap",
  "Abbrechen  Esc", "Cancelar  Esc")
X(REC_STOP, "停止录制", "停止錄影", "Stop recording", "録画を停止", "녹화 중지", "Arrêter l'enregistrement",
  "Aufnahme stoppen", "Detener grabación")
X(REC_PAUSE, "暂停  Ctrl+Shift+P", "暫停  Ctrl+Shift+P", "Pause  Ctrl+Shift+P", "一時停止  Ctrl+Shift+P",
  "일시 정지  Ctrl+Shift+P", "Pause  Ctrl+Shift+P", "Pause  Ctrl+Shift+P", "Pausar  Ctrl+Shift+P")
X(REC_RESUME, "继续  Ctrl+Shift+P", "繼續  Ctrl+Shift+P", "Resume  Ctrl+Shift+P", "再開  Ctrl+Shift+P",
  "재개  Ctrl+Shift+P", "Reprendre  Ctrl+Shift+P", "Fortsetzen  Ctrl+Shift+P", "Reanudar  Ctrl+Shift+P")
X(REC_DISCARD, "放弃录制", "放棄錄影", "Discard recording", "録画を破棄", "녹화 버리기",
  "Supprimer l'enregistrement", "Aufnahme verwerfen", "Descartar grabación")
X(REC_CURSOR, "录制鼠标", "錄製游標", "Record cursor", "カーソルを録画", "커서 녹화", "Capturer le curseur",
  "Cursor aufnehmen", "Grabar cursor")
X(REC_CLICK_FX, "点击高亮", "點擊高亮", "Click highlight", "クリック強調", "클릭 강조", "Surligner les clics",
  "Klick hervorheben", "Resaltar clics")
X(REC_COUNTDOWN, "倒计时", "倒數計時", "Countdown", "カウントダウン", "카운트다운", "Compte à rebours",
  "Countdown", "Cuenta atrás")
X(REC_AUD_OFF, "无声", "無聲", "Off", "無音", "끔", "Muet", "Aus", "Sin audio")
X(REC_AUD_SYS, "系统音", "系統音", "System", "システム", "시스템", "Système", "System", "Sistema")
X(REC_AUD_MIC, "麦克风", "麥克風", "Mic", "マイク", "마이크", "Micro", "Mikro", "Micro")
X(REC_AUD_BOTH, "全部", "全部", "Both", "両方", "모두", "Les deux", "Beide", "Ambos")
X(REC_AUD_MISSING, "无法采集：%s　实际录音：%s", "無法擷取：%s　實際錄音：%s",
  "Unavailable: %s   Recording audio: %s", "取得不可：%s　録音：%s", "사용 불가: %s   녹음: %s",
  "Indisponible : %s   Audio enregistré : %s", "Nicht verfügbar: %s   Audioaufnahme: %s",
  "No disponible: %s   Audio grabado: %s")
X(REC_AUD_LOST, "音源中断：%s　当前录音：%s", "音源中斷：%s　目前錄音：%s", "Audio lost: %s   Now recording: %s",
  "音声が中断：%s　現在の録音：%s", "음원 중단: %s   현재 녹음: %s", "Audio interrompu : %s   Audio restant : %s",
  "Audio unterbrochen: %s   Verbleibend: %s", "Audio interrumpido: %s   Audio restante: %s")
X(REC_AUD_PARTIAL, "%s（部分录音：%s）", "%s（部分錄音：%s）", "%s (partial audio: %s)", "%s（音声の一部のみ：%s）",
  "%s (일부만 녹음: %s)", "%s (audio partiel : %s)", "%s (Teilaufnahme: %s)", "%s (audio parcial: %s)")
X(REC_AUD_RESULT, "%s（音轨：%s）", "%s（音軌：%s）", "%s (audio: %s)", "%s（音声：%s）",
  "%s (오디오: %s)", "%s (audio : %s)", "%s (Audio: %s)", "%s (audio: %s)")
X(REC_MUTE, "静音", "靜音", "Mute", "ミュート", "음소거", "Couper le son", "Stummschalten", "Silenciar")
X(REC_UNMUTE, "取消静音", "取消靜音", "Unmute", "ミュート解除", "음소거 해제", "Réactiver le son",
  "Ton einschalten", "Activar audio")

/* ---- pins (pin.c) ---- */
X(PIN_OPACITY, "不透明度 %d%%", "不透明度 %d%%", "Opacity %d%%", "不透明度 %d%%", "불투명도 %d%%", "Opacité %d%%",
  "Deckkraft %d%%", "Opacidad %d%%")
X(PIN_COPIED, "已复制", "已複製", "Copied", "コピーしました", "복사됨", "Copié", "Kopiert", "Copiado")
X(PIN_COPY_FAILED, "复制失败", "複製失敗", "Copy failed", "コピーできません", "복사 실패", "Échec de la copie",
  "Kopieren fehlgeschlagen", "No se pudo copiar")
X(PIN_SAVED, "已保存", "已儲存", "Saved", "保存しました", "저장됨", "Enregistré", "Gespeichert", "Guardado")
X(PIN_SAVE_FAILED, "保存失败", "儲存失敗", "Save failed", "保存できません", "저장 실패", "Échec", "Fehlgeschlagen",
  "Error al guardar")
X(PM_COPY, "复制\tCtrl+C", "複製\tCtrl+C", "Copy\tCtrl+C", "コピー\tCtrl+C", "복사\tCtrl+C", "Copier\tCtrl+C",
  "Kopieren\tCtrl+C", "Copiar\tCtrl+C")
X(PM_SAVE,
  "另存为...\tCtrl+S", "另存新檔...\tCtrl+S", "Save as...\tCtrl+S", "名前を付けて保存...\tCtrl+S",
  "다른 이름으로 저장...\tCtrl+S", "Enregistrer sous...\tCtrl+S", "Speichern unter...\tCtrl+S",
  "Guardar como...\tCtrl+S")
X(PM_EDIT, "编辑图片\tSpace", "編輯圖片\tSpace", "Edit image\tSpace", "画像を編集\tSpace", "이미지 편집\tSpace",
  "Modifier l’image\tEspace", "Bild bearbeiten\tLeertaste", "Editar imagen\tEspacio")
X(PM_RESET, "恢复原始大小", "原始大小", "Original size", "元のサイズに戻す", "원래 크기로", "Taille d'origine",
  "Originalgröße", "Tamaño original")
X(PM_CLOSE, "关闭\tEsc", "關閉\tEsc", "Close\tEsc", "閉じる\tEsc", "닫기\tEsc", "Fermer\tEsc", "Schließen\tEsc",
  "Cerrar\tEsc")
X(PM_OCR, "复制文字", "複製文字", "Copy text", "テキストをコピー", "텍스트 복사", "Copier le texte", "Text kopieren",
  "Copiar texto")
X(PM_TOP_ALL, "贴图默认置顶", "貼圖預設置頂", "Keep pins on top by default", "ピンを既定で手前に表示",
  "기본적으로 고정 이미지를 위에", "Épingles au premier plan par défaut", "Pins standardmäßig im Vordergrund",
  "Imágenes fijas encima por defecto")
X(PM_TOP, "置顶这个贴图", "置頂這張貼圖", "This pin on top", "このピンを手前に表示", "이 고정 이미지를 위에",
  "Cette épingle au premier plan", "Diesen Pin im Vordergrund", "Esta imagen siempre visible")
X(RACK_TITLE, "晾衣架", "晾衣架", "Pin rack", "ピンラック", "이미지 보관대", "Porte-images", "Bilderablage", "Estante de imágenes")
X(RACK_HINT, "拖入贴图暂存，点击缩略图恢复", "拖入貼圖暫存，點擊縮圖還原", "Drop pins here; click a thumbnail to restore", "ピンをドロップして収納、クリックで復元", "이미지를 끌어 보관하고 클릭하여 복원", "Déposez une image ; cliquez pour la restaurer", "Bilder hier ablegen; zum Wiederherstellen anklicken", "Arrastra imágenes; pulsa una miniatura para restaurar")
X(RACK_POS_LABEL, "显示位置", "顯示位置", "Position", "表示位置", "표시 위치", "Position", "Position", "Posición")
X(RACK_TOP, "屏幕顶部居中", "螢幕頂部置中", "Top of screen, centered", "画面上部、中央", "화면 위쪽 가운데", "En haut de l’écran, centré", "Oben auf dem Bildschirm, zentriert", "Parte superior, centrado")
X(RACK_BOTTOM, "屏幕底部居中", "螢幕底部置中", "Bottom of screen, centered", "画面下部、中央", "화면 아래쪽 가운데", "En bas de l’écran, centré", "Unten auf dem Bildschirm, zentriert", "Parte inferior, centrado")
X(RACK_SETTINGS_HINT, "晾衣架会显示在当前显示器的工作区内。", "晾衣架會顯示在目前顯示器的工作區內。", "The rack stays within the current monitor's work area.", "ラックは現在のモニターの作業領域内に表示されます。", "보관대는 현재 모니터의 작업 영역 안에 표시됩니다.", "Le porte-images reste dans la zone de travail de l’écran actuel.", "Die Ablage bleibt im Arbeitsbereich des aktuellen Monitors.", "El estante permanece en el área de trabajo del monitor actual.")
X(PM_STORE, "收纳到晾衣架\tCtrl+H", "收納到晾衣架\tCtrl+H", "Store on rack\tCtrl+H", "ラックに収納\tCtrl+H", "보관대에 넣기\tCtrl+H", "Ranger sur le porte-images\tCtrl+H", "In Ablage legen\tCtrl+H", "Guardar en el estante\tCtrl+H")
X(RACK_RESTORE, "恢复贴图", "還原貼圖", "Restore pin", "ピンを復元", "이미지 복원", "Restaurer l’image", "Pin wiederherstellen", "Restaurar imagen")
X(RACK_CLOSE_ONE, "关闭贴图", "關閉貼圖", "Close pin", "ピンを閉じる", "이미지 닫기", "Fermer l’image", "Pin schließen", "Cerrar imagen")
X(RACK_CARD_CLASSIC, "经典相框", "經典相框", "Classic frame", "クラシックフレーム", "클래식 프레임", "Cadre classique", "Klassischer Rahmen", "Marco clásico")
X(RACK_CARD_POLAROID, "拍立得", "拍立得", "Polaroid", "ポラロイド", "폴라로이드", "Polaroid", "Polaroid", "Polaroid")
X(RACK_CARD_FILMSTRIP, "电影胶片", "電影膠片", "Film strip", "フィルム", "필름 스트립", "Pellicule", "Filmstreifen", "Tira de película")
X(RACK_HELP, "拖动排序 · 右键管理", "拖動排序 · 右鍵管理", "Drag to reorder · Right-click for options", "ドラッグで並べ替え · 右クリックで管理", "끌어 정렬 · 우클릭하여 관리", "Glisser pour trier · clic droit pour gérer", "Ziehen zum Sortieren · Rechtsklick für Optionen", "Arrastra para ordenar · clic derecho para gestionar")

/* ---- text recognition (ocr.c) ---- */
X(OCR_WORKING, "正在识别...", "正在辨識...", "Reading the text...", "読み取り中...", "인식 중...",
  "Lecture du texte...", "Text wird erkannt...", "Leyendo el texto...")
X(OCR_COPIED, "文字已复制", "文字已複製", "Text copied", "テキストをコピーしました", "텍스트 복사됨", "Texte copié",
  "Text kopiert", "Texto copiado")
X(QUICK_SAVED, "截图已保存", "截圖已儲存", "Screenshot saved", "スクリーンショットを保存しました", "스크린샷 저장됨",
  "Capture enregistrée", "Screenshot gespeichert", "Captura guardada")
X(OCR_NONE, "没有识别到文字", "沒有辨識到文字", "No text found", "文字が見つかりません", "텍스트를 찾지 못했습니다",
  "Aucun texte trouvé", "Kein Text gefunden", "No se encontró texto")
X(OCR_MISSING,
  "还没有安装文字识别模块", "尚未安裝文字辨識模組", "The text recognition module is not installed",
  "文字認識モジュールがインストールされていません", "텍스트 인식 모듈이 설치되지 않았습니다",
  "Le module de reconnaissance de texte n'est pas installé", "Das Texterkennungsmodul ist nicht installiert",
  "El módulo de reconocimiento de texto no está instalado")
X(OCR_FAILED, "识别失败", "辨識失敗", "Text recognition failed", "文字認識に失敗しました", "텍스트 인식 실패",
  "Échec de la reconnaissance", "Texterkennung fehlgeschlagen", "Error al reconocer el texto")
X(OCR_COPY, "复制", "複製", "Copy", "コピー", "복사", "Copier", "Kopieren", "Copiar")
X(OCR_SHOW_RESULT, "查看结果", "查看結果", "View result", "結果を見る", "결과 보기", "Voir résultat", "Ergebnis ansehen", "Ver resultado")
X(OCR_RESULT_SUMMARY,
  "%d行·均%d%%", "%d行·均%d%%", "%d lines · avg %d%%", "%d行·平均%d%%", "%d줄·평균%d%%",
  "%d lignes · moy. %d%%", "%d Zeilen · Ø %d%%", "%d líneas · media %d%%")
X(OCR_LOW_LINES,
  "%d行存疑·均%d%%", "%d行存疑·均%d%%", "%d low · avg %d%%", "%d行要確認·平均%d%%", "%d줄 주의·평균%d%%",
  "%d doute · moy. %d%%", "%d prüfen · Ø %d%%", "%d dudosas · media %d%%")
X(OCR_RESULT_TITLE, "识别结果", "識別結果", "Recognized text", "認識結果", "인식 결과", "Résultat OCR", "Erkennungsergebnis", "Texto reconocido")
X(OCR_RESULT_HEADER,
  "识别结果 · %d 项 · 平均 %d%%", "識別結果 · %d 項 · 平均 %d%%", "Results · %d items · avg %d%%",
  "認識結果 · %d 件 · 平均 %d%%", "인식 결과 · %d개 · 평균 %d%%", "Résultats · %d éléments · moy. %d%%",
  "Ergebnisse · %d Einträge · Ø %d%%", "Resultados · %d elementos · media %d%%")
X(OCR_COPY_ALL, "复制全部", "複製全部", "Copy all", "すべてコピー", "모두 복사", "Tout copier", "Alles kopieren", "Copiar todo")
X(OCR_COPY_SELECTED, "复制选中 (%d)", "複製所選 (%d)", "Copy selected (%d)", "選択をコピー (%d)", "선택 항목 복사 (%d)", "Copier la sélection (%d)", "Auswahl kopieren (%d)", "Copiar selección (%d)")
X(OCR_SELECTED_COUNT, "已选 %d 项", "已選 %d 項", "%d selected", "%d件選択", "%d개 선택", "%d sélectionné(s)", "%d ausgewählt", "%d seleccionados")
X(OCR_COPY_TRANSLATED, "复制译文", "複製譯文", "Copy translation", "訳文をコピー", "번역 복사", "Copier la traduction", "Übersetzung kopieren", "Copiar traducción")
X(OCR_BILINGUAL, "双语对照", "雙語對照", "Bilingual", "対訳", "양쪽 보기", "Bilingue", "Zweisprachig", "Bilingüe")
X(OCR_TRANSLATION_ONLY, "仅译文", "僅譯文", "Translation only", "訳文のみ", "번역만", "Traduction seule", "Nur Übersetzung", "Solo traducción")
X(OCR_RETRANSLATE, "重译", "重譯", "Retranslate", "再翻訳", "다시 번역", "Retraduire", "Neu übersetzen", "Volver a traducir")
X(OCR_EDITED, "已修改", "已修改", "Edited", "編集済み", "수정됨", "Modifié", "Bearbeitet", "Editado")
X(OCR_HIDE_RESULT, "收起结果", "收起結果", "Hide result", "結果を折りたたむ", "결과 접기", "Réduire le résultat", "Ergebnis einklappen", "Ocultar resultado")
X(OCR_TABLE, "表格", "表格", "Table", "表", "표", "Tableau", "Tabelle", "Tabla")
X(LONG_EDIT, "编辑长截图", "編輯長截圖", "Edit long screenshot", "長いスクリーンショットを編集",
  "긴 스크린샷 편집", "Modifier la capture longue", "Lange Aufnahme bearbeiten", "Editar captura larga")
X(OCR_TRANSLATE, "翻译", "翻譯", "Translate", "翻訳", "번역", "Traduire", "Übersetzen", "Traducir")
X(OCR_ORIGINAL, "原文", "原文", "Original", "原文", "원문", "Original", "Original", "Original")
X(OCR_TRANSLATION_LABEL, "译文", "譯文", "Translation", "訳文", "번역", "Traduction", "Übersetzung", "Traducción")
X(TRANSLATE_WORKING, "翻译中", "翻譯中", "Translating", "翻訳中", "번역 중", "Traduction", "Übersetzen", "Traduciendo")
X(TRANSLATE_FAILED, "翻译失败", "翻譯失敗", "Translation failed", "翻訳に失敗しました", "번역 실패", "Échec de la traduction", "Übersetzung fehlgeschlagen", "Error al traducir")
X(TRANSLATE_ALREADY_CHINESE, "检测到中文，已跳过翻译", "偵測到中文，已略過翻譯",
  "Chinese text detected; translation skipped", "中国語のテキストを検出したため、翻訳をスキップしました",
  "중국어 텍스트가 감지되어 번역을 건너뛰었습니다", "Texte chinois détecté ; traduction ignorée",
  "Chinesischer Text erkannt; Übersetzung übersprungen", "Se detectó texto chino; se omitió la traducción")

/* ---- the long screenshot (scroll.c) ---- */
X(LONG_HINT, "滚动页面，自动拼接", "捲動頁面，自動拼接", "Scroll the page: it is stitched as you go", "ページをスクロールすると自動でつなぎます",
  "페이지를 스크롤하면 자동으로 이어 붙입니다", "Faites défiler la page : elle est assemblée au fur et à mesure",
  "Seite scrollen: sie wird laufend zusammengesetzt", "Desplaza la página: se va uniendo sola")
X(LONG_AUTO, "自动滚动中（点击暂停）", "自動捲動中（點擊暫停）", "Auto-scrolling (click to pause)", "自動スクロール中（クリックで一時停止）",
  "자동 스크롤 중(클릭하여 일시정지)", "Défilement auto (cliquer pour suspendre)", "Automatisches Scrollen (Klick pausiert)",
  "Desplazamiento automático (clic para pausar)")
X(LONG_AUTO_PAUSED, "自动滚动已暂停（点击继续）", "自動捲動已暫停（點擊繼續）", "Paused (click to resume)", "一時停止中（クリックで再開）",
  "일시정지됨(클릭하여 재개)", "En pause (cliquer pour reprendre)", "Pausiert (Klick setzt fort)", "En pausa (clic para continuar)")
X(LONG_AUTO_END, "已到底", "已到底", "Bottom reached", "最後まで到達", "끝까지 도달", "Bas de page atteint", "Ende erreicht",
  "Final de la página")
X(LONG_AUTO_MANUAL, "请手动滚动", "請手動捲動", "Scroll manually", "手動でスクロールしてください", "직접 스크롤해 주세요",
  "Faites défiler manuellement", "Bitte manuell scrollen", "Desplaza manualmente")
X(LONG_LOST, "滚得太快了，往回滚一点", "捲得太快了，往回捲一點", "Too fast: scroll back a little", "速すぎます。少し戻してください", "너무 빠릅니다. 조금 되돌려 주세요",
  "Trop vite : revenez un peu en arrière", "Zu schnell: ein Stück zurückscrollen",
  "Demasiado rápido: vuelve un poco atrás")
X(LONG_FULL, "已经到最大长度", "已達最大長度", "As long as it can get", "これ以上は長くできません", "최대 길이에 도달했습니다",
  "Longueur maximale atteinte", "Maximale Länge erreicht", "Longitud máxima alcanzada")

/* ---- preferences: the text recognition page (settings.c, ocr_get.c) ---- */
X(O_STATE_NONE, "文字识别模块：未安装", "文字辨識模組：未安裝", "Text recognition module: not installed", "文字認識モジュール: 未インストール",
  "텍스트 인식 모듈: 설치되지 않음", "Module de reconnaissance de texte : non installé", "Texterkennungsmodul: nicht installiert",
  "Módulo de reconocimiento de texto: no instalado")
X(O_STATE_OK, "文字识别模块：已安装（%d MB）", "文字辨識模組：已安裝（%d MB）", "Text recognition module: installed (%d MB)",
  "文字認識モジュール: インストール済み (%d MB)", "텍스트 인식 모듈: 설치됨 (%d MB)", "Module de reconnaissance de texte : installé (%d Mo)",
  "Texterkennungsmodul: installiert (%d MB)", "Módulo de reconocimiento de texto: instalado (%d MB)")
X(Q_STATE_NONE, "二维码模块：未安装", "QR Code 模組：未安裝", "QR module: not installed", "QR モジュール: 未インストール", "QR 모듈: 설치되지 않음", "Module QR : non installé", "QR-Modul: nicht installiert", "Módulo QR: no instalado")
X(Q_STATE_OK, "二维码模块：已安装（%d MB）", "QR Code 模組：已安裝（%d MB）", "QR module: installed (%d MB)", "QR モジュール: インストール済み (%d MB)", "QR 모듈: 설치됨 (%d MB)", "Module QR : installé (%d Mo)", "QR-Modul: installiert (%d MB)", "Módulo QR: instalado (%d MB)")
X(Q_HINT,
  "可选模块。从 SnapRail 的 GitHub 发布页下载二维码助手和许可证。安装后可在截图编辑页用二维码按钮或 Ctrl+Q 识别选区。",
  "選用模組。從 SnapRail 的 GitHub 發布頁下載 QR Code 助手與授權條款。安裝後可在截圖編輯頁用 QR Code 按鈕或 Ctrl+Q 辨識選取範圍。",
  "Optional module. Downloads the QR helper and its license from SnapRail's GitHub releases. Once installed, use the QR button or Ctrl+Q in the capture editor.",
  "オプションのモジュールです。SnapRail の GitHub リリースから QR ヘルパーとライセンスを取得します。導入後、キャプチャ編集画面の QR ボタンまたは Ctrl+Q で選択範囲を認識できます。",
  "선택 모듈입니다. SnapRail GitHub 릴리스에서 QR 도우미와 라이선스를 다운로드합니다. 설치 후 캡처 편집 화면에서 QR 버튼 또는 Ctrl+Q로 선택 영역을 인식합니다.",
  "Module facultatif. Télécharge l'assistant QR et sa licence depuis les versions GitHub de SnapRail. Une fois installé, utilisez le bouton QR ou Ctrl+Q dans l’éditeur.",
  "Optionales Modul. Lädt den QR-Helfer samt Lizenz aus den GitHub-Veröffentlichungen von SnapRail. Danach erkennt die QR-Schaltfläche oder Ctrl+Q den ausgewählten Bereich.",
  "Módulo opcional. Descarga el asistente QR y su licencia desde las versiones de SnapRail en GitHub. Una vez instalado, usa el botón QR o Ctrl+Q en el editor.")
X(BACKEND_LABEL, "推理后端：", "推論後端：", "Inference backend:", "推論バックエンド:", "추론 백엔드:", "Backend d’inférence :", "Inference-Backend:", "Backend de inferencia:")
X(BACKEND_AUTO, "自动", "自動", "Auto", "自動", "자동", "Auto", "Automatisch", "Automático")
X(BACKEND_VULKAN, "Vulkan", "Vulkan", "Vulkan", "Vulkan", "Vulkan", "Vulkan", "Vulkan", "Vulkan")
X(BACKEND_AVX2, "AVX2", "AVX2", "AVX2", "AVX2", "AVX2", "AVX2", "AVX2", "AVX2")
X(BACKEND_CPU, "CPU", "CPU", "CPU", "CPU", "CPU", "CPU", "CPU", "CPU")
X(F_TITLE, "公式识别", "公式辨識", "Formula recognition", "数式認識", "수식 인식", "Reconnaissance de formules", "Formelerkennung", "Reconocimiento de fórmulas")
X(F_STATE_NONE, "公式识别模块：未安装", "公式辨識模組：未安裝", "Formula recognition module: not installed", "数式認識モジュール: 未インストール", "수식 인식 모듈: 설치되지 않음", "Module de reconnaissance de formules : non installé", "Formelerkennungsmodul: nicht installiert", "Módulo de reconocimiento de fórmulas: no instalado")
X(F_STATE_OK, "公式识别模块：已安装（%d MB）", "公式辨識模組：已安裝（%d MB）", "Formula recognition module: installed (%d MB)", "数式認識モジュール: インストール済み (%d MB)", "수식 인식 모듈: 설치됨 (%d MB)", "Module de reconnaissance de formules : installé (%d Mo)", "Formelerkennungsmodul: installiert (%d MB)", "Módulo de reconocimiento de fórmulas: instalado (%d MB)")
X(F_HINT,
  "可选模块（约 82 MB）。使用本机 Texo-Distill 识别并复制 LaTeX；后端可在上方选择。",
  "選用模組（約 82 MB）。使用本機 Texo-Distill 辨識並複製 LaTeX；可在上方選擇後端。",
  "Optional module (about 82 MB). Recognizes and copies LaTeX locally with Texo-Distill; choose a backend above.",
  "オプション（約 82 MB）。ローカルの Texo-Distill で数式を認識してコピーします。バックエンドは上で選べます。",
  "선택 모듈(약 82MB)입니다. 로컬 Texo-Distill로 수식을 인식해 복사합니다. 위에서 백엔드를 선택하세요.",
  "Module facultatif (environ 82 Mo). Reconnaît et copie les formules localement avec Texo-Distill ; choisissez le backend ci-dessus.",
  "Optionales Modul (etwa 82 MB). Erkennt und kopiert Formeln lokal mit Texo-Distill; Backend oben auswählen.",
  "Módulo opcional (unos 82 MB). Reconoce y copia fórmulas localmente con Texo-Distill; elige el backend arriba.")
X(F_CHECK_FAILED, "公式识别模块文件校验失败，请重试。", "公式辨識模組檔案驗證失敗，請重試。", "Formula module files failed verification. Try again.", "数式認識モジュールの検証に失敗しました。もう一度お試しください。", "수식 모듈 파일 검증에 실패했습니다. 다시 시도하세요.", "La vérification du module de formules a échoué. Réessayez.", "Die Prüfung der Formelmoduldateien ist fehlgeschlagen. Bitte erneut versuchen.", "Falló la verificación de los archivos del módulo de fórmulas. Inténtalo de nuevo.")
X(F_FILES_MISSING, "缺少本机 Texo-Distill 模型或 CrispEmbed Vulkan 运行库文件。", "缺少本機 Texo-Distill 模型或 CrispEmbed Vulkan 執行庫檔案。", "The local Texo-Distill model or CrispEmbed Vulkan runtime files are missing.", "ローカルの Texo-Distill モデルまたは CrispEmbed Vulkan ランタイムが見つかりません。", "로컬 Texo-Distill 모델 또는 CrispEmbed Vulkan 런타임 파일이 없습니다.", "Le modèle Texo-Distill local ou le runtime Vulkan de CrispEmbed est introuvable.", "Das lokale Texo-Distill-Modell oder die CrispEmbed-Vulkan-Laufzeit fehlt.", "Falta el modelo local Texo-Distill o el runtime Vulkan de CrispEmbed.")
X(F_SOURCE_PICK, "请选择包含 texo-distill-q8_0.gguf 的文件夹。", "請選擇包含 texo-distill-q8_0.gguf 的資料夾。", "Select the folder containing texo-distill-q8_0.gguf.", "texo-distill-q8_0.gguf を含むフォルダーを選択してください。", "texo-distill-q8_0.gguf 파일이 있는 폴더를 선택하세요.", "Sélectionnez le dossier contenant texo-distill-q8_0.gguf.", "Wählen Sie den Ordner mit texo-distill-q8_0.gguf.", "Selecciona la carpeta que contiene texo-distill-q8_0.gguf.")
X(F_RUNTIME_PICK, "请选择包含 CrispEmbed Vulkan 运行库文件的文件夹。", "請選擇包含 CrispEmbed Vulkan 執行庫檔案的資料夾。", "Select the folder containing the CrispEmbed Vulkan runtime files.", "CrispEmbed Vulkan ランタイムファイルを含むフォルダーを選択してください。", "CrispEmbed Vulkan 런타임 파일이 있는 폴더를 선택하세요.", "Sélectionnez le dossier contenant les fichiers du runtime Vulkan CrispEmbed.", "Wählen Sie den Ordner mit den CrispEmbed-Vulkan-Laufzeitdateien.", "Selecciona la carpeta que contiene los archivos del runtime Vulkan de CrispEmbed.")
X(F_NO_RESULT, "选区里没有识别到公式。", "選取範圍內沒有辨識到公式。", "No formula was recognized in the selection.", "選択範囲から数式を認識できませんでした。", "선택 영역에서 수식을 인식하지 못했습니다.", "Aucune formule reconnue dans la sélection.", "In der Auswahl wurde keine Formel erkannt.", "No se reconoció ninguna fórmula en la selección.")
X(F_ERROR, "公式识别失败。请检查 CrispEmbed 运行库和 Texo-Distill 模型。", "公式辨識失敗。請檢查 CrispEmbed 執行庫與 Texo-Distill 模型。", "Formula recognition failed. Check the CrispEmbed runtime and Texo-Distill model.", "数式認識に失敗しました。CrispEmbed ランタイムと Texo-Distill モデルを確認してください。", "수식 인식에 실패했습니다. CrispEmbed 런타임과 Texo-Distill 모델을 확인하세요.", "Échec de la reconnaissance. Vérifiez le runtime CrispEmbed et le modèle Texo-Distill.", "Formelerkennung fehlgeschlagen. Prüfen Sie CrispEmbed-Laufzeit und Texo-Distill-Modell.", "Falló el reconocimiento. Comprueba el runtime CrispEmbed y el modelo Texo-Distill.")
X(F_INSTALL_BTN, "安装模块", "安裝模組", "Install module", "モジュールをインストール", "모듈 설치", "Installer le module", "Modul installieren", "Instalar módulo")
X(O_INSTALL_BTN, "下载并安装", "下載並安裝", "Download and install", "ダウンロードして導入", "다운로드 및 설치", "Télécharger et installer",
  "Laden und installieren", "Descargar e instalar")
X(O_CANCEL_BTN, "取消", "取消", "Cancel", "キャンセル", "취소", "Annuler", "Abbrechen", "Cancelar")
X(O_REMOVE_BTN, "删除模块", "移除模組", "Remove", "削除", "제거", "Supprimer", "Entfernen", "Quitar")
X(O_CHECK_FAILED, "下载的文件校验没有通过，请再试一次。", "下載的檔案驗證失敗，請再試一次。", "The download did not pass verification. Try again.",
  "ダウンロードしたファイルを検証できませんでした。もう一度お試しください。", "다운로드한 파일을 확인하지 못했습니다. 다시 시도하세요.",
  "Le fichier téléchargé n'a pas pu être vérifié. Réessayez.",
  "Der Download hat die Prüfung nicht bestanden. Bitte erneut versuchen.",
  "La descarga no superó la verificación. Inténtalo de nuevo.")
X(O_WRITE_FAILED, "无法写入程序所在的文件夹。", "無法寫入程式所在的資料夾。", "Cannot write to the program's folder.", "プログラムのフォルダーに書き込めません。",
  "프로그램 폴더에 쓸 수 없습니다.", "Impossible d'écrire dans le dossier du programme.",
  "In den Programmordner kann nicht geschrieben werden.", "No se puede escribir en la carpeta del programa.")
X(O_HINT,
  "可选模块：下载约 38 MB，独立安装约 81 MB；已装公式模块时额外约 21 MB。文字和表格在本机识别；自动依次尝试 Vulkan、AVX2、CPU。",
  "選用模組：下載約 38 MB，單獨安裝約 81 MB；已裝公式模組時額外約 21 MB。文字和表格在本機辨識；自動依序嘗試 Vulkan、AVX2、CPU。",
  "Optional module: 38 MB download, 81 MB standalone, or 21 MB extra with Formula installed. Text and tables are recognized locally; Auto tries Vulkan, AVX2, then CPU.",
  "オプション（ダウンロード約 38 MB、単独で約 81 MB、数式モジュール導入済みなら追加約 21 MB）。文字と表をローカル認識します。自動では Vulkan、AVX2、CPU の順に試します。",
  "선택 모듈입니다(다운로드 약 38MB, 단독 설치 약 81MB, 수식 모듈이 있으면 추가 약 21MB). 글자와 표를 로컬에서 인식하며 자동은 Vulkan, AVX2, CPU 순으로 시도합니다.",
  "Module facultatif : 38 Mo à télécharger, 81 Mo seul ou 21 Mo supplémentaires avec Formules. Reconnaît texte et tableaux localement ; Auto essaie Vulkan, AVX2 puis CPU.",
  "Optionales Modul: 38 MB Download, 81 MB allein oder 21 MB zusätzlich mit Formeln. Erkennt Text und Tabellen lokal; Auto versucht Vulkan, AVX2 und dann CPU.",
  "Módulo opcional: 38 MB de descarga, 81 MB independiente o 21 MB adicionales con Fórmulas. Reconoce texto y tablas localmente; Auto prueba Vulkan, AVX2 y luego CPU.")

/* ---- the save dialog (image.S); | stands for the separator between filter parts ---- */
X(SAVE_FILTER,
  "PNG 图片 (*.png)|*.png|JPEG 图片 (*.jpg)|*.jpg;*.jpeg|BMP 图片 (*.bmp)|*.bmp|",
  "PNG 圖片 (*.png)|*.png|JPEG 圖片 (*.jpg)|*.jpg;*.jpeg|BMP 圖片 (*.bmp)|*.bmp|",
  "PNG image (*.png)|*.png|JPEG image (*.jpg)|*.jpg;*.jpeg|BMP image (*.bmp)|*.bmp|",
  "PNG 画像 (*.png)|*.png|JPEG 画像 (*.jpg)|*.jpg;*.jpeg|BMP 画像 (*.bmp)|*.bmp|",
  "PNG 이미지 (*.png)|*.png|JPEG 이미지 (*.jpg)|*.jpg;*.jpeg|BMP 이미지 (*.bmp)|*.bmp|",
  "Image PNG (*.png)|*.png|Image JPEG (*.jpg)|*.jpg;*.jpeg|Image BMP (*.bmp)|*.bmp|",
  "PNG-Bild (*.png)|*.png|JPEG-Bild (*.jpg)|*.jpg;*.jpeg|BMP-Bild (*.bmp)|*.bmp|",
  "Imagen PNG (*.png)|*.png|Imagen JPEG (*.jpg)|*.jpg;*.jpeg|Imagen BMP (*.bmp)|*.bmp|")
X(SAVE_TITLE, "保存截图", "儲存截圖", "Save the capture", "キャプチャを保存", "캡처 저장",
  "Enregistrer la capture", "Aufnahme speichern", "Guardar captura")

/* ---- more of `capture --wait` (CAP_SEL): here at the end, so the numbers of the rows the capture uses stay ---- */
X(CAP_TEXT,
  "已识别文字\n", "已辨識文字\n", "Text recognized\n", "テキストを認識しました\n", "텍스트 인식됨\n",
  "Texte reconnu\n", "Text erkannt\n", "Texto reconocido\n")
X(CAP_LONG,
  "长截图已结束\n", "長截圖已結束\n", "Long screenshot ended\n", "長いスクリーンショットを終了しました\n",
  "긴 스크린샷 종료됨\n", "Capture longue terminée\n", "Lange Aufnahme beendet\n", "Captura larga terminada\n")
X(CAP_CANCELLED,
  "截图已取消\n", "截圖已取消\n", "Capture cancelled\n", "キャプチャをキャンセルしました\n", "캡처 취소됨\n",
  "Capture annulée\n", "Aufnahme abgebrochen\n", "Captura cancelada\n")

/* ---- preferences: opening SnapRail for one capture (settings.c) ---- */
X(G_OPEN_CAPTURE,
  "打开即截图，截完退出", "開啟即截圖，截完結束", "Capture on opening, quit when done", "起動したらキャプチャし、終わったら終了",
  "실행하면 캡처하고 끝나면 종료", "Capturer à l'ouverture, puis quitter", "Beim Öffnen aufnehmen, danach beenden",
  "Capturar al abrir y luego salir")
X(G_OPEN_CAPTURE_NOTE,
  "打开 SnapRail 就直接截图，截完（贴图也都关掉后）自动退出。\n开机启动的 SnapRail 仍然驻留托盘。\n按住 Shift 打开 SnapRail 进入首选项。",
  "開啟 SnapRail 就直接截圖，截完（貼圖也都關閉後）自動結束。\n開機啟動的 SnapRail 仍然常駐系統匣。\n按住 Shift 開啟 SnapRail 進入偏好設定。",
  "Opening SnapRail now starts a capture; it quits when the capture is done and its pins are closed.\n"
  "Started with Windows, it still stays in the tray.\nHold Shift while opening SnapRail for Settings.",
  "SnapRail を起動するとすぐキャプチャし、終わると（ピンもすべて閉じたら）終了します。\n"
  "Windows 起動時に実行された SnapRail はトレイに残ります。\nShift を押しながら起動すると設定が開きます。",
  "SnapRail를 실행하면 바로 캡처하고, 끝나면(고정 이미지도 모두 닫으면) 종료합니다.\n"
  "Windows 시작 시 실행된 SnapRail는 트레이에 남습니다.\nShift를 누른 채 실행하면 설정이 열립니다.",
  "Ouvrir SnapRail lance une capture ; il se ferme une fois la capture finie et ses épingles fermées.\n"
  "Lancé au démarrage, il reste dans la zone de notification.\nMaintenez Maj en ouvrant SnapRail pour les préférences.",
  "Beim Öffnen nimmt SnapRail gleich auf und beendet sich, wenn die Aufnahme fertig und ihre Pins geschlossen sind.\n"
  "Mit Windows gestartet, bleibt es im Tray.\nUmschalt beim Öffnen gedrückt halten: Einstellungen.",
  "Abrir SnapRail inicia una captura; se cierra al terminarla y cerrar sus imágenes fijadas.\n"
  "Iniciado con Windows, sigue en la bandeja.\nMantén Mayús al abrir SnapRail para los ajustes.")

/* Additional toolbar, tray and settings text. Keep prior ranges contiguous. */
X(TIP_MORE, "更多操作  Shift+F10", "更多操作  Shift+F10", "More actions  Shift+F10", "その他の操作  Shift+F10",
  "추가 작업  Shift+F10", "Autres actions  Shift+F10", "Weitere Aktionen  Shift+F10", "Más acciones  Shift+F10")
X(TRAY_CAPTURE_TOOLS, "截图工具", "截圖工具", "Capture tools", "キャプチャツール", "캡처 도구",
  "Outils de capture", "Aufnahmewerkzeuge", "Herramientas de captura")
X(TRAY_PINS, "贴图", "貼圖", "Pinned images", "ピン留め画像", "고정 이미지",
  "Images épinglées", "Angeheftete Bilder", "Imágenes fijadas")
X(TAB_ADVANCED, "高级", "進階", "Advanced", "詳細設定", "고급", "Avancé", "Erweitert", "Avanzado")
X(SETTINGS_BACK, "返回高级", "返回進階", "Back to Advanced", "詳細設定に戻る", "고급으로 돌아가기",
  "Retour aux options avancées", "Zurück zu Erweitert", "Volver a Avanzado")
X(G_STARTUP_GROUP, "启动与托盘", "啟動與系統匣", "Startup and tray", "起動とトレイ", "시작 및 트레이",
  "Démarrage et zone de notification", "Start und Infobereich", "Inicio y bandeja")
X(G_PINS_GROUP, "贴图", "貼圖", "Pinned images", "ピン留め画像", "고정 이미지",
  "Images épinglées", "Angeheftete Bilder", "Imágenes fijadas")
X(C_FILES_GROUP, "保存", "儲存", "Saving", "保存", "저장", "Enregistrement", "Speichern", "Guardado")
X(SETTINGS_SAVE_FAILED, "无法保存设置。请确认配置文件可以写入。", "無法儲存設定。請確認設定檔可寫入。",
  "Could not save settings. Check that the settings file is writable.",
  "設定を保存できません。設定ファイルに書き込めるか確認してください。",
  "설정을 저장할 수 없습니다. 설정 파일에 쓰기 가능한지 확인하세요.",
  "Impossible d'enregistrer les préférences. Vérifiez que le fichier est accessible en écriture.",
  "Einstellungen konnten nicht gespeichert werden. Prüfen Sie den Schreibzugriff auf die Datei.",
  "No se pudieron guardar los ajustes. Comprueba que el archivo permite escritura.")
X(H_CLEAR, "清除快捷键", "清除快速鍵", "Clear shortcut", "ショートカットを解除", "단축키 지우기",
  "Effacer le raccourci", "Tastenkürzel löschen", "Borrar atajo")
X(SC_MORE, "更多操作", "更多操作", "More actions", "その他の操作", "추가 작업", "Autres actions",
  "Weitere Aktionen", "Más acciones")
X(SC_TOOLBAR_FOCUS, "移动工具栏焦点", "移動工具列焦點", "Move toolbar focus", "ツールバーのフォーカスを移動",
  "도구 모음 포커스 이동", "Déplacer le focus de la barre", "Fokus in der Werkzeugleiste", "Mover foco en la barra")
X(SC_TOOLBAR_ACTIVATE, "执行焦点按钮", "執行焦點按鈕", "Activate focused button", "フォーカス中のボタンを実行",
  "포커스에 있는 버튼 실행", "Activer le bouton ciblé", "Fokussierte Schaltfläche auslösen", "Activar botón enfocado")
X(SC_PIN_EDIT, "编辑贴图", "編輯貼圖", "Edit pinned image", "ピン留め画像を編集", "고정 이미지 편집",
  "Modifier l’image épinglée", "Angeheftetes Bild bearbeiten", "Editar imagen fijada")
X(K_SPACE, "空格", "空白鍵", "Space", "Space", "Space", "Espace", "Leertaste", "Espacio")
X(K_ENTER_SPACE, "Enter 或空格", "Enter 或空白鍵", "Enter or Space", "Enter または Space", "Enter 또는 Space",
  "Entrée ou Espace", "Eingabe oder Leertaste", "Intro o Espacio")

#include "pref_text.inc"

#endif
