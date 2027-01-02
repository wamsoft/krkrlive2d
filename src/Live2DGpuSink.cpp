// GPU 版の描画部: ドライバのメッシュ出力版の描画列 → 本体の 2D メッシュ描画口
// (説明は Live2DGpuSink.h)
#include "tp_stub.h"
#include "krkrz_log.h"
#include "Live2DGpuSink.h"

#ifdef LIVE2D_MESH

#include <cstring>
#include <string>

#ifndef TVP_HAS_GPU_MESH2D_API
#error "tp_stub が古い: GPU 版には TVPGpuDrawMesh2D (TVP_HAS_GPU_MESH2D_API) を持つ tp_stub が要る"
#endif

namespace {

// 一度だけ出すログ
enum : unsigned int {
  WARN_MOSAIC = 1 << 0,
  WARN_ALPHA_BLEND = 1 << 1,
  WARN_DRAW_FAILED = 1 << 2,
};

const char *ColorBlendName(int blend)
{
  switch (blend) {
  case LIVE2D_COLOR_BLEND_ADD_GLOW: return "AddGlow";
  case LIVE2D_COLOR_BLEND_DARKEN: return "Darken";
  case LIVE2D_COLOR_BLEND_COLOR_BURN: return "ColorBurn";
  case LIVE2D_COLOR_BLEND_LINEAR_BURN: return "LinearBurn";
  case LIVE2D_COLOR_BLEND_LIGHTEN: return "Lighten";
  case LIVE2D_COLOR_BLEND_COLOR_DODGE: return "ColorDodge";
  case LIVE2D_COLOR_BLEND_OVERLAY: return "Overlay";
  case LIVE2D_COLOR_BLEND_SOFT_LIGHT: return "SoftLight";
  case LIVE2D_COLOR_BLEND_HARD_LIGHT: return "HardLight";
  case LIVE2D_COLOR_BLEND_LINEAR_LIGHT: return "LinearLight";
  case LIVE2D_COLOR_BLEND_HUE: return "Hue";
  case LIVE2D_COLOR_BLEND_COLOR: return "Color";
  default: return "unknown";
  }
}

void Warn(const char *message)
{
  KRKRZ_LOG_WARNING(ttstr(TJS_W("GPU: ")) + ttstr(message));
}

}

Live2DGpuSink::Live2DGpuSink()
: mWarned(0)
, mWarnedBlend(0)
{
}

Live2DGpuSink::~Live2DGpuSink()
{
}

bool
Live2DGpuSink::Available()
{
  // 本体が 2D メッシュの描画口を持つか (GPU モードと、OpenGL ES 版の本体)。
  // SDL_GPU のデバイスは要らないので TVPGpuGetDevice ではなく関数表の有無で見る。
  // 関数表を持たない古い本体では TVPGpuGetHostApi が無い (呼ぶと例外) ので、そのときはデバイスで見る
  try {
    return TVPGpuGetHostApi() != nullptr;
  } catch (...) {
    return TVPGpuGetDevice() != nullptr;
  }
}

void *
Live2DGpuSink::CreateTexture(int width, int height, const void *rgba)
{
  if (width <= 0 || height <= 0 || !rgba) return nullptr;
  // 縮小して描くことが多い (2048 四方の画像を画面の一部へ) ので GL 版と同じくミップマップを持たせる
  void *tex = TVPGpuCreateMesh2DTexture((tjs_uint)width, (tjs_uint)height, TVP_MESH2D_TEXTURE_MIPMAPS);
  if (!tex) return nullptr;
  if (!TVPGpuUpdateMesh2DTexture(tex, 0, 0, (tjs_uint)width, (tjs_uint)height, rgba, width * 4, TVP_MESH2D_PIXEL_RGBA)) {
    TVPGpuReleaseMesh2DTexture(tex);
    return nullptr;
  }
  return tex;
}

void
Live2DGpuSink::ReleaseTexture(void *texture)
{
  if (texture) TVPGpuReleaseMesh2DTexture(texture);
}

void
Live2DGpuSink::DrawMesh(const Live2DMeshBatch &batch)
{
  if (!batch.commandCount || !batch.vertexCount || !batch.indexCount) return;

  mItems.clear();
  mItems.reserve(sizeof(tTVPGpuMesh2DItem) * batch.commandCount);
  auto push = [this](const tTVPGpuMesh2DItem &it) {
    const unsigned char *p = reinterpret_cast<const unsigned char*>(&it);
    mItems.insert(mItems.end(), p, p + sizeof(it));
  };

  for (unsigned int i = 0; i < batch.commandCount; i++) {
    const Live2DMeshCommand &c = batch.commands[i];
    tTVPGpuMesh2DItem it;
    std::memset(&it, 0, sizeof(it));
    it.colorScale = 1.0f;
    it.alphaMul = 1.0f;

    switch (c.type) {
    case LIVE2D_MESH_MASK_BEGIN:
      // マスクの作り直し: ステンシルを 0 で塗る
      it.type = TVP_MESH2D_ITEM_CLEAR_STENCIL;
      it.stencilRef = 0;
      push(it);
      break;

    case LIVE2D_MESH_MASK_SHAPE:
      // マスクの形: ステンシルを 1 にする (テクスチャの α が閾値を超えるところ)
      if (!c.texture) break;
      it.type = TVP_MESH2D_ITEM_DRAW;
      it.texture = c.texture;
      it.stencil = TVP_MESH2D_STENCIL_WRITE;
      it.stencilRef = 1;
      it.firstIndex = c.firstIndex;
      it.indexCount = c.indexCount;
      it.baseVertex = c.baseVertex;
      push(it);
      break;

    case LIVE2D_MESH_DRAW:
      // テクスチャが無いものは GL 版と同じく描かない
      if (!c.texture) break;
      if (c.flags & LIVE2D_MESH_FLAG_MOSAIC) {
        // モザイクは描画先の取り込みが要るので描けない
        if (!(mWarned & WARN_MOSAIC)) {
          mWarned |= WARN_MOSAIC;
          Warn("mosaic drawables are not supported; skipped");
        }
        break;
      }
      if (c.alphaBlend != 0) {
        // Atop / Out などはオフスクリーンの中身を切り抜く (影を髪の形に収める等) ための合成。
        // オフスクリーンが無いと通常合成で描くより省くほうが元に近い (切り抜き用の形が上に乗らない)
        if (!(mWarned & WARN_ALPHA_BLEND)) {
          mWarned |= WARN_ALPHA_BLEND;
          Warn("alpha blend types other than Over (5.3 offscreen compositing) are not supported; skipped");
        }
        break;
      }
      it.type = TVP_MESH2D_ITEM_DRAW;
      it.texture = c.texture;
      it.firstIndex = c.firstIndex;
      it.indexCount = c.indexCount;
      it.baseVertex = c.baseVertex;
      it.screenColor[0] = c.screenColor[0];
      it.screenColor[1] = c.screenColor[1];
      it.screenColor[2] = c.screenColor[2];
      if (c.mask == LIVE2D_MESH_MASK_INSIDE) {
        it.stencil = TVP_MESH2D_STENCIL_TEST;
        it.stencilRef = 1;
      } else if (c.mask == LIVE2D_MESH_MASK_OUTSIDE) {
        it.stencil = TVP_MESH2D_STENCIL_TEST;
        it.stencilRef = 0;
      }
      switch (c.colorBlend) {
      case LIVE2D_COLOR_BLEND_NORMAL:
        it.blend = TVP_MESH2D_BLEND_ALPHA;
        break;
      case LIVE2D_COLOR_BLEND_ADD_COMPATIBLE:
      case LIVE2D_COLOR_BLEND_ADD:
        it.blend = TVP_MESH2D_BLEND_ADD_ALPHA;
        break;
      case LIVE2D_COLOR_BLEND_MULTIPLY_COMPATIBLE:
      case LIVE2D_COLOR_BLEND_MULTIPLY:
        it.blend = TVP_MESH2D_BLEND_MULTIPLY;
        it.post = TVP_MESH2D_POST_MUL_ALPHA;
        break;
      case LIVE2D_COLOR_BLEND_SCREEN:
        it.blend = TVP_MESH2D_BLEND_SCREEN;
        it.post = TVP_MESH2D_POST_MUL_ALPHA;
        break;
      default:
        // 描画先を読む合成 (5.3 以降) は描けないので近いもので描く
        if (c.colorBlend == LIVE2D_COLOR_BLEND_ADD_GLOW) {
          it.blend = TVP_MESH2D_BLEND_ADD_ALPHA;
        } else {
          it.blend = TVP_MESH2D_BLEND_ALPHA;
        }
        if (c.colorBlend >= 0 && c.colorBlend < 32 && !(mWarnedBlend & (1u << c.colorBlend))) {
          mWarnedBlend |= (1u << c.colorBlend);
          std::string msg = std::string("color blend ") + ColorBlendName(c.colorBlend) + " is not supported; approximated";
          Warn(msg.c_str());
        }
        break;
      }
      push(it);
      break;
    }
  }

  const tjs_uint32 itemCount = (tjs_uint32)(mItems.size() / sizeof(tTVPGpuMesh2DItem));
  if (!itemCount) return;

  tTVPGpuMesh2DBatch b;
  std::memset(&b, 0, sizeof(b));
  b.size = sizeof(b);
  b.itemSize = sizeof(tTVPGpuMesh2DItem);
  std::memcpy(b.matrix, batch.matrix, sizeof(b.matrix));
  b.opacity = 1.0f;
  // Cubism のマスクは縁がぼけた α なので、その中ほどで切る
  b.maskThreshold = 0.5f;
  b.positions = batch.positions;
  b.texCoords = batch.texCoords;
  b.colors = batch.colors;
  b.vertexCount = batch.vertexCount;
  b.indices = batch.indices;
  b.indexCount = batch.indexCount;
  b.items = reinterpret_cast<const tTVPGpuMesh2DItem*>(mItems.data());
  b.itemCount = itemCount;
  if (!TVPGpuDrawMesh2D(&b) && !(mWarned & WARN_DRAW_FAILED)) {
    mWarned |= WARN_DRAW_FAILED;
    Warn("TVPGpuDrawMesh2D failed (no drawing Canvas?)");
  }
}

#endif // LIVE2D_MESH
