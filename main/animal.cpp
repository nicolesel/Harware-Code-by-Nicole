#include "animal.h"

// ==== TFLite Micro ====
#include "tensorflow/lite/micro/all_ops_resolver.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/schema_generated.h"
#include "tensorflow/lite/version.h"

#include "pilot_test.cc" // extern const unsigned char model_data[]; extern const int model_data_len;

using namespace tflite;

// ------- Parámetros de entrada -------
static const int IN_W = 192;
static const int IN_H = 192;
static const float CONF_TH = 0.50f;

// ------- Arena/TFLM -------
static constexpr int kTensorArenaSize = 250 * 1024;
static uint8_t tensor_arena[kTensorArenaSize];

static const Model* model = nullptr;
static MicroInterpreter* interpreter = nullptr;
static TfLiteTensor* input = nullptr;
static TfLiteTensor* output = nullptr;

// flags cuantización
static bool in_is_int8  = false;
static float in_scale   = 1.0f;
static int   in_zero    = 0;

static bool out_is_int8 = false;
static float out_scale  = 1.0f;
static int   out_zero   = 0;

static void read_quant_params(TfLiteTensor* t, bool* is_int8, float* scale, int* zero) {
  *is_int8 = (t->type == kTfLiteInt8);
  *scale = 1.0f; *zero = 0;
  if (t->quantization.type == kTfLiteAffineQuantization) {
    auto* q = (TfLiteAffineQuantization*)t->quantization.params;
    if (q && q->scale && q->scale->size > 0)  *scale = q->scale->data[0];
    if (q && q->zero_point && q->zero_point->size > 0) *zero = q->zero_point->data[0];
  }
}

static inline void write_pixel_to_input(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
  const int idx3 = (y * IN_W + x) * 3;
  if (in_is_int8) {
    // Normalizamos a 0..1 y cuantizamos con scale/zero
    float rn = r / 255.0f;
    float gn = g / 255.0f;
    float bn = b / 255.0f;
    input->data.int8[idx3 + 0] = (int8_t)lrintf((rn / in_scale) + in_zero);
    input->data.int8[idx3 + 1] = (int8_t)lrintf((gn / in_scale) + in_zero);
    input->data.int8[idx3 + 2] = (int8_t)lrintf((bn / in_scale) + in_zero);
  } else {
    input->data.f[idx3 + 0] = r / 255.0f;
    input->data.f[idx3 + 1] = g / 255.0f;
    input->data.f[idx3 + 2] = b / 255.0f;
  }
}

static void resize_rgb565_to_input(const camera_fb_t* fb) {
  const int srcW = fb->width, srcH = fb->height;
  const uint16_t* src = (const uint16_t*)fb->buf;
  for (int y = 0; y < IN_H; ++y) {
    int sy = y * srcH / IN_H;
    for (int x = 0; x < IN_W; ++x) {
      int sx = x * srcW / IN_W;
      uint16_t p = src[sy * srcW + sx];
      uint8_t r = ((p >> 11) & 0x1F) << 3;
      uint8_t g = ((p >> 5)  & 0x3F) << 2;
      uint8_t b = ( p        & 0x1F) << 3;
      write_pixel_to_input(x, y, r, g, b);
    }
  }
}

bool animal_init() {
  model = GetModel(pilot_test);
  if (!model || model->version() != TFLITE_SCHEMA_VERSION) {
    Serial.println("animal_init: modelo inválido o schema mismatch");
    return false;
  }
  static AllOpsResolver resolver;
  static MicroInterpreter static_interpreter(model, resolver, tensor_arena, kTensorArenaSize);
  interpreter = &static_interpreter;

  if (interpreter->AllocateTensors() != kTfLiteOk) {
    Serial.println("animal_init: AllocateTensors() falló. Sube kTensorArenaSize.");
    return false;
  }

  input  = interpreter->input(0);
  output = interpreter->output(0);

  // leer quant params
  read_quant_params(input,  &in_is_int8,  &in_scale,  &in_zero);
  read_quant_params(output, &out_is_int8, &out_scale, &out_zero);

  Serial.printf("input:  type=%d dims=[", input->type);
  for (int i=0;i<input->dims->size;i++) Serial.printf("%d%s", input->dims->data[i], i+1<input->dims->size?",":"");
  Serial.println("]");
  Serial.printf("output: type=%d dims=[", output->type);
  for (int i=0;i<output->dims->size;i++) Serial.printf("%d%s", output->dims->data[i], i+1<output->dims->size?",":"");
  Serial.println("]");

  if (in_is_int8)  Serial.printf("IN  INT8 scale=%f zero=%d\n",  in_scale,  in_zero);
  if (out_is_int8) Serial.printf("OUT INT8 scale=%f zero=%d\n", out_scale, out_zero);

  return true;
}

// Ayuda para leer el layout del output en runtime.
// Devuelve true si el layout es reconocido y setea num_preds/feat_idx correctamente.
static bool parse_output_layout(const TfLiteTensor* out, int& num_preds, int& feats,
                                int& axis_preds, int& axis_feats) {
  // Casos comunes:
  // [1, 5, N] => features=5 en eje 1, preds en eje 2
  // [1, N, 5] => preds en eje 1, features=5 en eje 2
  if (out->dims->size != 3) return false;
  int b = out->dims->data[0];
  int d1= out->dims->data[1];
  int d2= out->dims->data[2];
  if (b != 1) return false;

  if (d1 == 5) { // [1,5,N]
    feats = 5; num_preds = d2;
    axis_feats = 1; axis_preds = 2;
    return true;
  }
  if (d2 == 5) { // [1,N,5]
    feats = 5; num_preds = d1;
    axis_feats = 2; axis_preds = 1;
    return true;
  }

  // Si no es binario puro, igualmente intentamos
  if (d1 > 5) { // [1, (5+cls), N]
    feats = d1; num_preds = d2;
    axis_feats = 1; axis_preds = 2;
    return true;
  }
  if (d2 > 5) { // [1, N, (5+cls)]
    feats = d2; num_preds = d1;
    axis_feats = 2; axis_preds = 1;
    return true;
  }
  return false;
}

bool getAnimal() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("¡Error al obtener imagen!");
    return;
  }
  AnimalDet det_out;
  if (!fb || !interpreter) return false;

  // 1) preparar input
  resize_rgb565_to_input(fb);

  // 2) correr modelo
  if (interpreter->Invoke() != kTfLiteOk) {
    Serial.println("getAnimal: Invoke() falló");
    return false;
  }

  // 3) preparar lectura de salida (dequant si hace falta)
  const bool out_is_float = (output->type == kTfLiteFloat32);
  auto deq = [&](int8_t v)->float {
    // (v - zero) * scale
    return (float(v) - float(out_zero)) * out_scale;
  };

  int num_preds=0, feats=0, axis_preds=0, axis_feats=0;
  if (!parse_output_layout(output, num_preds, feats, axis_preds, axis_feats)) {
    Serial.println("getAnimal: output layout no reconocido");
    return false;
  }

  // Función para leer (x,y,w,h,conf) del índice i según layout
  auto read_feat = [&](int i, int k)->float {
    // indices: [batch, ?, ?] donde ? son ejes de preds y feats
    int idx0 = 0;
    int idx1 = (axis_preds == 1) ? i : k;
    int idx2 = (axis_preds == 2) ? i : k;
    int flat = (idx0 * output->dims->data[1] * output->dims->data[2]) +
               (idx1 * output->dims->data[2]) + idx2;
    if (out_is_float) {
      return output->data.f[flat];
    } else {
      return deq(output->data.int8[flat]);
    }
  };

  // 4) buscar mejor conf
  int best_i = -1;
  float best_conf = 0.0f;
  for (int i = 0; i < num_preds; ++i) {
    float conf = read_feat(i, 4);
    if (conf > best_conf) {
      best_conf = conf;
      best_i = i;
    }
  }

  if (det_out) {
    if (best_i >= 0) {
      det_out->x    = read_feat(best_i, 0);
      det_out->y    = read_feat(best_i, 1);
      det_out->w    = read_feat(best_i, 2);
      det_out->h    = read_feat(best_i, 3);
      det_out->conf = best_conf;
      det_out->found= (best_conf >= CONF_TH);
    } else {
      det_out->found = false;
      det_out->conf  = 0.0f;
      det_out->x = det_out->y = det_out->w = det_out->h = 0.0f;
    }
  }
  return (best_conf >= CONF_TH);
}
