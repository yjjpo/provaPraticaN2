# Streaming de áudio com GStreamer (RTP/UDP)

Disciplina: Sistemas Multimídia (CMP 1103) — PUC Goiás.

## Estrutura do projeto

```
src/transmissor.c          código do transmissor
src/receptor.c             código do receptor (jitter buffer, diagnóstico de perdas, simulação de rede)
src/servidor.c, cliente.c  interfaces gráficas GTK 3 (atividade final)
build.bat                  compila os dois programas para bin/
gui.bat                    compila e abre as interfaces gráficas (precisa do MSYS2)
bin/                       executáveis gerados (transmissor.exe e receptor.exe)
```

## Requisitos

- **Windows** com o **GStreamer 1.x MinGW 64-bit** instalado (testado com a 1.28.6, instalação completa, que traz os
  plugins `rtpmanager` e `netsim`) e **gcc** (MinGW-w64).
- O instalador do GStreamer adiciona a pasta `bin` ao `PATH`. Se um `.exe` reclamar de DLL não encontrada, abra um
  terminal novo (ou adicione `C:\Program Files\gstreamer\1.0\mingw_x86_64\bin` ao `PATH`).
- Para conferir se os elementos existem: `gst-inspect-1.0 rtpjitterbuffer` (e o mesmo para `netsim`).

## Compilação

1) Abra o terminal MSYS2 UCRT64 na pasta do projeto (ou execute o .bat pelo Windows, se o PATH do MSYS2 estiver configurado).

2) Compile tudo uma vez:
      gui.bat build

3) Para testar:
   prova 2: preview local + transmissão simultânea:
      gui.bat preview

  3.1) Abre o cliente.exe + servidor_preview_transmissao.exe
  3.2) No cliente, clique em iniciar recepção. No servidor, configure, IP, porta, resolução e FPSm depois clique em "Iniciar previe + transmissão"
  3.3) Para testar na mesma máquina, use IP 127.0.0.1e porta 5000 nos dois programas.
  
4) Para abrir uma janela individual:
      gui.bat cliente
      gui.bat servidor
      gui.bat cliente-av
      gui.bat servidor-av
      gui.bat servidor-fonte
      gui.bat servidor-preview

Arquivos adicionados em src/:
  servidor_preview_transmissao.c


### Argumentos

| Programa | Uso | Padrão |
|---|---|---|
| Transmissor | `transmissor [host] [porta] [escala\|teste\|mic] [vlc]` | `127.0.0.1 5000 escala` (RTP) |
| Receptor | `receptor [porta] [latencia_ms] [perda_%] [atraso_max_ms]` | `5000 200 0 0` |



### Exemplos
```
bin\transmissor.exe 127.0.0.1 5000 mic
```