@echo off
setlocal
rem ================================================================
rem GUI.BAT - Compila e executa as versoes do projeto de streaming.
rem
rem COMANDOS:
rem   gui.bat                 Abre o projeto ORIGINAL (cliente + servidor).
rem   gui.bat build           Compila os originais e as alternativas.
rem   gui.bat audio-video     Abre o cliente 02 e o servidor 01 (audio + video).
rem   gui.bat fonte           Abre o cliente original e o servidor 03 (selecao de fonte).
rem   gui.bat preview         Abre o cliente original e o servidor 04 (preview + transmissao).
rem
rem Para executar cada janela separadamente:
rem   gui.bat cliente
rem   gui.bat servidor
rem   gui.bat cliente-av
rem   gui.bat servidor-av
rem   gui.bat servidor-fonte
rem   gui.bat servidor-preview
rem
rem Os arquivos novos devem ficar dentro de src\ com os nomes abaixo.
rem ================================================================

cd /d "%~dp0"

rem Prioriza as bibliotecas do MSYS2 UCRT64.
set "PATH=C:\msys64\ucrt64\bin;%PATH%"

rem Usa um cache de plugins separado para o GStreamer do MSYS2.
set "GST_REGISTRY=%LOCALAPPDATA%\gstreamer-msys2-registry.bin"

if "%~1"=="" goto original
if /i "%~1"=="build" goto compilar
if /i "%~1"=="original" goto original
if /i "%~1"=="audio-video" goto audio_video
if /i "%~1"=="fonte" goto selecao_fonte
if /i "%~1"=="preview" goto preview_transmissao
if /i "%~1"=="cliente" goto cliente_original
if /i "%~1"=="servidor" goto servidor_original
if /i "%~1"=="cliente-av" goto cliente_av
if /i "%~1"=="servidor-av" goto servidor_av
if /i "%~1"=="servidor-fonte" goto servidor_fonte
if /i "%~1"=="servidor-preview" goto servidor_preview

echo.
echo Uso: gui.bat [build ^| original ^| audio-video ^| fonte ^| preview]
echo      gui.bat [cliente ^| servidor ^| cliente-av ^| servidor-av ^| servidor-fonte ^| servidor-preview]
echo.
exit /b 1

:compilar
if not exist bin mkdir bin
where pkg-config >nul 2>nul
if errorlevel 1 (
    echo [!] pkg-config nao foi encontrado. Abra o terminal MSYS2 UCRT64 e verifique o PATH.
    exit /b 1
)

for /f "delims=" %%i in ('pkg-config --cflags --libs gtk+-3.0 gstreamer-1.0') do set "FLAGS=%%i"
if not defined FLAGS (
    echo [!] Nao foi possivel obter as flags do GTK 3 e GStreamer pelo pkg-config.
    exit /b 1
)

echo.
echo [1/6] Compilando servidor original...
gcc src\servidor.c -Wall -o bin\servidor.exe %FLAGS% || goto erro

echo [2/5] Compilando cliente original...
gcc src\cliente.c -Wall -o bin\cliente.exe %FLAGS% || goto erro

echo [3/5] Compilando servidor de audio e video (01)...
gcc src\01_servidor_audio_video.c -Wall -o bin\servidor_audio_video.exe %FLAGS% || goto erro

echo [4/5] Compilando cliente de audio e video (02)...
gcc src\02_cliente_audio_video.c -Wall -o bin\cliente_audio_video.exe %FLAGS% || goto erro

echo [5/6] Compilando servidor com selecao de fonte (03)...
gcc src\03_servidor_selecao_fonte.c -Wall -o bin\servidor_selecao_fonte.exe %FLAGS% || goto erro

echo [6/6] Compilando servidor com preview local + transmissao (04)...
gcc src\04_servidor_preview_transmissao.c -Wall -o bin\servidor_preview_transmissao.exe %FLAGS% || goto erro

echo.
echo [+] Todos os executaveis foram compilados em bin\.
echo [+] Para testar audio e video: gui.bat audio-video
echo [+] Para testar selecao de fonte: gui.bat fonte
echo [+] Para testar preview + transmissao: gui.bat preview
exit /b 0

:original
if not exist bin\cliente.exe goto compilar_antes
if not exist bin\servidor.exe goto compilar_antes
start "" "bin\cliente.exe"
start "" "bin\servidor.exe"
exit /b 0

:audio_video
if not exist bin\cliente_audio_video.exe goto compilar_antes
if not exist bin\servidor_audio_video.exe goto compilar_antes
rem O receptor e aberto primeiro; depois abra a transmissao nas duas janelas.
start "" "bin\cliente_audio_video.exe"
timeout /t 1 /nobreak >nul
start "" "bin\servidor_audio_video.exe"
exit /b 0

:selecao_fonte
if not exist bin\cliente.exe goto compilar_antes
if not exist bin\servidor_selecao_fonte.exe goto compilar_antes
rem O cliente original recebe MPEG-TS/UDP do servidor com fonte selecionavel.
start "" "bin\cliente.exe"
timeout /t 1 /nobreak >nul
start "" "bin\servidor_selecao_fonte.exe"
exit /b 0

:preview_transmissao
if not exist bin\cliente.exe goto compilar_antes
if not exist bin\servidor_preview_transmissao.exe goto compilar_antes
start "" "bin\cliente.exe"
timeout /t 1 /nobreak >nul
start "" "bin\servidor_preview_transmissao.exe"
exit /b 0

:cliente_original
if not exist bin\cliente.exe goto compilar_antes
"bin\cliente.exe"
exit /b 0

:servidor_original
if not exist bin\servidor.exe goto compilar_antes
"bin\servidor.exe"
exit /b 0

:cliente_av
if not exist bin\cliente_audio_video.exe goto compilar_antes
"bin\cliente_audio_video.exe"
exit /b 0

:servidor_av
if not exist bin\servidor_audio_video.exe goto compilar_antes
"bin\servidor_audio_video.exe"
exit /b 0

:servidor_fonte
if not exist bin\servidor_selecao_fonte.exe goto compilar_antes
"bin\servidor_selecao_fonte.exe"
exit /b 0

:servidor_preview
if not exist bin\servidor_preview_transmissao.exe goto compilar_antes
"bin\servidor_preview_transmissao.exe"
exit /b 0

:compilar_antes
echo [!] Executaveis nao encontrados. Compilando todas as versoes...
call "%~f0" build
if errorlevel 1 exit /b 1
rem Apos compilar, execute novamente o comando desejado.
echo.
echo [+] Compilacao concluida. Execute novamente o comando escolhido.
exit /b 0

:erro
echo.
echo [!] Erro durante a compilacao. Confira a mensagem acima e os plugins/bibliotecas instalados.
exit /b 1
