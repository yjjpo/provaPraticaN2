#include <gtk/gtk.h>
#include <gst/gst.h>
#include <stdio.h>

static GtkWidget *campo_ip, *campo_porta, *combo_resolucao, *combo_fps;
static GtkWidget *botao_iniciar, *botao_parar, *rotulo_estado;
static GstElement *pipeline = NULL;
static GstPad *pad_tee_preview = NULL, *pad_tee_rede = NULL;
static guint id_bus = 0;
static gchar destino[128] = "";

static void mostra_estado(const gchar *texto) {
  gchar *s = g_strdup_printf("Estado: %s", texto);
  gtk_label_set_text(GTK_LABEL(rotulo_estado), s);
  g_free(s);
}

static void liberar_pipeline(void) {
  if (id_bus) {
    g_source_remove(id_bus);
    id_bus = 0;
  }
  if (pipeline) {
    gst_element_set_state(pipeline, GST_STATE_NULL);
    if (pad_tee_preview) {
      GstElement *tee = gst_bin_get_by_name(GST_BIN(pipeline), "tee_video");
      if (tee) {
        gst_element_release_request_pad(tee, pad_tee_preview);
        gst_object_unref(tee);
      }
      gst_object_unref(pad_tee_preview);
      pad_tee_preview = NULL;
    }
    if (pad_tee_rede) {
      GstElement *tee = gst_bin_get_by_name(GST_BIN(pipeline), "tee_video");
      if (tee) {
        gst_element_release_request_pad(tee, pad_tee_rede);
        gst_object_unref(tee);
      }
      gst_object_unref(pad_tee_rede);
      pad_tee_rede = NULL;
    }
    gst_object_unref(pipeline);
    pipeline = NULL;
  }
}

static void parar_transmissao(void) {
  liberar_pipeline();
  gtk_widget_set_sensitive(botao_iniciar, TRUE);
  gtk_widget_set_sensitive(botao_parar, FALSE);
}

static gboolean ao_receber_mensagem(GstBus *bus, GstMessage *msg, gpointer dados) {
  (void)bus; (void)dados;
  if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
    GError *erro = NULL;
    gchar *detalhes = NULL;
    gst_message_parse_error(msg, &erro, &detalhes);
    gchar *texto = g_strdup_printf("erro: %s", erro ? erro->message : "falha desconhecida");
    id_bus = 0;
    parar_transmissao();
    mostra_estado(texto);
    g_free(texto);
    if (erro) g_error_free(erro);
    g_free(detalhes);
    return G_SOURCE_REMOVE;
  }
  if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_STATE_CHANGED &&
      pipeline && GST_MESSAGE_SRC(msg) == GST_OBJECT(pipeline)) {
    GstState novo;
    gst_message_parse_state_changed(msg, NULL, &novo, NULL);
    if (novo == GST_STATE_PLAYING) {
      gchar *texto = g_strdup_printf("preview local ativo; transmitindo para %s", destino);
      mostra_estado(texto);
      g_free(texto);
    }
  }
  return G_SOURCE_CONTINUE;
}

static GtkWidget *novo_combo(const gchar *itens[], int ativo) {
  GtkWidget *c = gtk_combo_box_text_new();
  for (int i = 0; itens[i]; i++)
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(c), itens[i]);
  gtk_combo_box_set_active(GTK_COMBO_BOX(c), ativo);
  return c;
}

static void adicionar_linha(GtkWidget *grade, int linha, const gchar *nome, GtkWidget *campo) {
  GtkWidget *rotulo = gtk_label_new(nome);
  gtk_widget_set_halign(rotulo, GTK_ALIGN_START);
  gtk_widget_set_hexpand(campo, TRUE);
  gtk_grid_attach(GTK_GRID(grade), rotulo, 0, linha, 1, 1);
  gtk_grid_attach(GTK_GRID(grade), campo, 1, linha, 1, 1);
}

static gboolean ligar_tee_a_queue(GstElement *tee, GstElement *queue, GstPad **pad_guardado) {
  GstPad *pad_src = gst_element_request_pad_simple(tee, "src_%u");
  GstPad *pad_sink = gst_element_get_static_pad(queue, "sink");
  if (!pad_src || !pad_sink) {
    if (pad_src) {
      gst_element_release_request_pad(tee, pad_src);
      gst_object_unref(pad_src);
    }
    if (pad_sink) gst_object_unref(pad_sink);
    return FALSE;
  }
  GstPadLinkReturn resultado = gst_pad_link(pad_src, pad_sink);
  gst_object_unref(pad_sink);
  if (resultado != GST_PAD_LINK_OK) {
    gst_element_release_request_pad(tee, pad_src);
    gst_object_unref(pad_src);
    return FALSE;
  }
  *pad_guardado = pad_src;
  return TRUE;
}

static void iniciar_transmissao(GtkButton *botao, gpointer dados) {
  (void)botao; (void)dados;
  if (pipeline) return;

  const gchar *ip = gtk_entry_get_text(GTK_ENTRY(campo_ip));
  int porta = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(campo_porta));
  if (!g_hostname_is_ip_address(ip)) {
    mostra_estado("IP de destino invalido");
    return;
  }

  gchar *res_txt = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo_resolucao));
  gchar *fps_txt = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo_fps));
  int largura = 640, altura = 360, fps = 25;
  if (res_txt) sscanf(res_txt, "%dx%d", &largura, &altura);
  if (fps_txt) fps = atoi(fps_txt);
  g_free(res_txt);
  g_free(fps_txt);

  GstElement *p = gst_pipeline_new("servidor-preview-transmissao");
  GstElement *fonte = gst_element_factory_make("videotestsrc", "fonte_video");
  GstElement *capsfilter = gst_element_factory_make("capsfilter", "qualidade_video");
  GstElement *tee = gst_element_factory_make("tee", "tee_video");
  GstElement *q_preview = gst_element_factory_make("queue", "fila_preview");
  GstElement *conv_preview = gst_element_factory_make("videoconvert", "conversor_preview");
  GstElement *saida_local = gst_element_factory_make("autovideosink", "tela_local");
  GstElement *q_rede = gst_element_factory_make("queue", "fila_rede");
  GstElement *conv_rede = gst_element_factory_make("videoconvert", "conversor_rede");
  GstElement *enc = gst_element_factory_make("x264enc", "codificador");
  GstElement *parse = gst_element_factory_make("h264parse", "analisador_h264");
  GstElement *mux = gst_element_factory_make("mpegtsmux", "multiplexador");
  GstElement *udp = gst_element_factory_make("udpsink", "destino_udp");

  GstElement *itens[] = {fonte, capsfilter, tee, q_preview, conv_preview, saida_local,
                         q_rede, conv_rede, enc, parse, mux, udp};
  if (!p) {
    mostra_estado("nao foi possivel criar a pipeline");
    return;
  }
  for (guint i = 0; i < G_N_ELEMENTS(itens); i++) {
    if (!itens[i]) {
      mostra_estado("plugin/elemento ausente; confira a instalacao do GStreamer");
      for (guint j = 0; j < G_N_ELEMENTS(itens); j++)
        if (itens[j]) gst_object_unref(itens[j]);
      gst_object_unref(p);
      return;
    }
  }

  g_object_set(fonte, "is-live", TRUE, NULL);
  gst_util_set_object_arg(G_OBJECT(fonte), "pattern", "smpte");
  GstCaps *caps = gst_caps_new_simple("video/x-raw",
      "width", G_TYPE_INT, largura,
      "height", G_TYPE_INT, altura,
      "framerate", GST_TYPE_FRACTION, fps, 1, NULL);
  g_object_set(capsfilter, "caps", caps, NULL);
  gst_caps_unref(caps);

  g_object_set(enc, "bitrate", 1200, "key-int-max", fps, NULL);
  gst_util_set_object_arg(G_OBJECT(enc), "tune", "zerolatency");
  gst_util_set_object_arg(G_OBJECT(enc), "speed-preset", "ultrafast");
  g_object_set(parse, "config-interval", -1, NULL);
  g_object_set(mux, "alignment", 7, NULL);
  g_object_set(udp, "host", ip, "port", porta, "sync", FALSE, NULL);
  g_object_set(q_preview, "leaky", 2, "max-size-buffers", 3, NULL);
  g_object_set(q_rede, "max-size-time", (guint64)2 * GST_SECOND, NULL);

  gst_bin_add_many(GST_BIN(p), fonte, capsfilter, tee,
      q_preview, conv_preview, saida_local,
      q_rede, conv_rede, enc, parse, mux, udp, NULL);

  gboolean ok = gst_element_link_many(fonte, capsfilter, tee, NULL) &&
      gst_element_link_many(q_preview, conv_preview, saida_local, NULL) &&
      gst_element_link_many(q_rede, conv_rede, enc, parse, mux, udp, NULL) &&
      ligar_tee_a_queue(tee, q_preview, &pad_tee_preview) &&
      ligar_tee_a_queue(tee, q_rede, &pad_tee_rede);

  if (!ok) {
    mostra_estado("nao foi possivel conectar os elementos da pipeline");
    if (pad_tee_preview) { gst_element_release_request_pad(tee, pad_tee_preview); gst_object_unref(pad_tee_preview); pad_tee_preview = NULL; }
    if (pad_tee_rede) { gst_element_release_request_pad(tee, pad_tee_rede); gst_object_unref(pad_tee_rede); pad_tee_rede = NULL; }
    gst_object_unref(p);
    return;
  }

  pipeline = p;
  g_snprintf(destino, sizeof(destino), "%s:%d (%dx%d, %d FPS)", ip, porta, largura, altura, fps);
  GstBus *bus = gst_element_get_bus(pipeline);
  id_bus = gst_bus_add_watch(bus, ao_receber_mensagem, NULL);
  gst_object_unref(bus);
  gtk_widget_set_sensitive(botao_iniciar, FALSE);
  gtk_widget_set_sensitive(botao_parar, TRUE);
  mostra_estado("iniciando preview e transmissao...");
  if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
    parar_transmissao();
    mostra_estado("nao foi possivel iniciar; confira os plugins de video");
  }
}

static void interromper(GtkButton *botao, gpointer dados) {
  (void)botao; (void)dados;
  parar_transmissao();
  mostra_estado("parado");
}

static void ao_fechar(GtkWidget *janela, gpointer dados) {
  (void)janela; (void)dados;
  liberar_pipeline();
  gtk_main_quit();
}

int main(int argc, char **argv) {
  gst_init(&argc, &argv);
  gtk_init(&argc, &argv);

  GtkWidget *janela = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(janela), "Servidor - Preview local + transmissao");
  gtk_window_set_default_size(GTK_WINDOW(janela), 470, 300);
  gtk_container_set_border_width(GTK_CONTAINER(janela), 14);
  g_signal_connect(janela, "destroy", G_CALLBACK(ao_fechar), NULL);

  campo_ip = gtk_entry_new();
  gtk_entry_set_text(GTK_ENTRY(campo_ip), "127.0.0.1");
  campo_porta = gtk_spin_button_new_with_range(1024, 65535, 1);
  gtk_spin_button_set_value(GTK_SPIN_BUTTON(campo_porta), 5000);
  const gchar *resolucoes[] = {"320x240", "640x360", "1280x720", NULL};
  const gchar *taxas[] = {"15", "25", "30", "60", NULL};
  combo_resolucao = novo_combo(resolucoes, 1);
  combo_fps = novo_combo(taxas, 1);

  GtkWidget *grade = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grade), 10);
  gtk_grid_set_column_spacing(GTK_GRID(grade), 12);
  adicionar_linha(grade, 0, "IP de destino", campo_ip);
  adicionar_linha(grade, 1, "Porta UDP", campo_porta);
  adicionar_linha(grade, 2, "Resolucao (qualidade)", combo_resolucao);
  adicionar_linha(grade, 3, "FPS (qualidade)", combo_fps);

  botao_iniciar = gtk_button_new_with_label("Iniciar preview + transmissao");
  botao_parar = gtk_button_new_with_label("Parar");
  gtk_widget_set_sensitive(botao_parar, FALSE);
  g_signal_connect(botao_iniciar, "clicked", G_CALLBACK(iniciar_transmissao), NULL);
  g_signal_connect(botao_parar, "clicked", G_CALLBACK(interromper), NULL);
  GtkWidget *botoes = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(botoes), botao_iniciar, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(botoes), botao_parar, FALSE, FALSE, 0);
  rotulo_estado = gtk_label_new("Estado: aguardando configuracao");
  gtk_widget_set_halign(rotulo_estado, GTK_ALIGN_START);

  GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
  gtk_box_pack_start(GTK_BOX(caixa), grade, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(caixa), botoes, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(caixa), rotulo_estado, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(janela), caixa);
  gtk_widget_show_all(janela);
  gtk_main();
  return 0;
}
