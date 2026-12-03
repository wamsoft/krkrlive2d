#ifndef __LIVE2D_GPU_SINK__
#define __LIVE2D_GPU_SINK__

// GPU 版 (本体の GPU モード = SDL_GPU 向け)
//   ドライバのメッシュ出力版 (LIVE2D_MESH) が渡す描画列を、本体の 2D メッシュ描画口
//   (tp_stub の TVPGpuDrawMesh2D) へ渡して描く。テクスチャも本体に作らせる。

#ifdef LIVE2D_MESH

#include <ilive2d.h>
#include <vector>

class Live2DGpuSink : public ILive2DMeshSink
{
public:
  Live2DGpuSink();
  virtual ~Live2DGpuSink();

  // 本体が 2D メッシュ描画口を持つか
  static bool Available();

  virtual void *CreateTexture(int width, int height, const void *rgba);
  virtual void ReleaseTexture(void *texture);
  virtual void DrawMesh(const Live2DMeshBatch &batch);

private:
  std::vector<unsigned char> mItems;   // tTVPGpuMesh2DItem の列 (itemSize 単位)
  unsigned int mWarned;                // 一度だけ出すログ (ビット)
  unsigned int mWarnedBlend;           // 一度だけ出す合成モードのログ (ビット)
};

#endif

#endif
