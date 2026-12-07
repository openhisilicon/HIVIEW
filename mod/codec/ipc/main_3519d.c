#if defined(GSF_CPU_3519d)

#define _GNU_SOURCE
#include <unistd.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

#include "inc/gsf.h"
#include "fw/comm/inc/proc.h"
#include "fw/comm/inc/sstat.h"
#include "mod/bsp/inc/bsp.h"
#include "mod/svp/inc/svp.h"
#include "mod/rtsps/inc/rtsps.h"
#include "codec.h"
#include "cfg.h"
#include "msg_func.h"
#include "mpp.h"
#include "rgn.h"
#include "venc.h"
#include "lens.h"
#include "main_func.h"

static int channel3 = 0; 
static int stitch   = 0; // codec_ipc.vi.avs;

// if compile error, please add PIC_XXX to sample_comm.h:PIC_SIZE_E;
#ifndef HAVE_PIC_288P
#warning "PIC_288P => PIC_CIF"
#define PIC_288P PIC_CIF
#endif
#ifndef HAVE_PIC_400P
#warning "PIC_400P => PIC_CIF"
#define PIC_400P PIC_CIF
#endif
#ifndef HAVE_PIC_512P
#warning "PIC_512P => PIC_D1_PAL"
#define PIC_512P PIC_D1_PAL
#endif
#ifndef HAVE_PIC_2048P
#warning "PIC_2448x2048 => PIC_2592x1944"
#define PIC_2448x2048 PIC_2592x1944
#endif
#ifndef HAVE_PIC_640P
#warning "PIC_640P => PIC_512P"
#define PIC_640P PIC_512P
#endif
#ifndef HAVE_PIC_1536P
#warning "PIC_2592x1536 => PIC_2592x1520"
#define PIC_2592x1536 PIC_2592x1520
#endif
#ifndef HAVE_PIC_6000P
#warning "PIC_2592x1536 => PIC_2592x1520"
#define PIC_8000x6000 PIC_7680x4320
#endif

#define PIC_WIDTH(w, h) \
          (w >= 8000)?PIC_8000x6000:\
          (w >= 7680)?PIC_7680x4320:\
          (w >= 4000)?PIC_4000x3000:\
          (w >= 3840 && h >= 2160)?PIC_3840x2160:\
          (w >= 3840 && h >= 1730)?PIC_3840X1730:\
          (w >= 3200 && h >= 1440)?PIC_3200X1440:\
          (w >= 2560 && h >= 1152)?PIC_2560X1152:\
          (w >= 2688 && h >= 1520)?PIC_2688x1520:\
          (w >= 2592 && h >= 1944)?PIC_2592x1944:\
          (w >= 2592 && h >= 1536)?PIC_2592x1536:\
          (w >= 2592 && h >= 1520)?PIC_2592x1520:\
          (w >= 2448 && h >= 2048)?PIC_2448x2048:\
          (w >= 1920)?PIC_1080P:\
          (w >= 1904 && h >= 1520)?PIC_1904x1520:\
          (w >= 1280 && h >= 1024)?PIC_1280X1024:\
          (w >= 1280 && h >= 800)?PIC_1280X800:  \
          (w >= 1280)?PIC_720P: \
          (w >= 720 && h >= 576)?PIC_D1_PAL: \
          (w >= 720 && h >= 480)?PIC_D1_NTSC:\
          (w >= 640 && h >= 640)?PIC_640P: \
          (w >= 640 && h >= 512)?PIC_512P: \
          (w >= 640 && h >= 360)?PIC_360P: \
          (w >= 400 && h >= 400)?PIC_400P: \
          (w >= 384 && h >= 288)?PIC_288P: \
          PIC_CIF

static gsf_resolu_t __pic_wh[PIC_BUTT] = {
      [PIC_8000x6000] = {0, 8000, 6000},
      [PIC_7680x4320] = {0, 7680, 4320},
      [PIC_4000x3000] = {0, 4000, 3000},
      [PIC_3840x2160] = {0, 3840, 2160},
      [PIC_3840X1730] = {0, 3840, 1730},
      [PIC_3200X1440] = {0, 3200, 1440},
      [PIC_2560X1152] = {0, 2560, 1152},
      [PIC_2688x1520] = {0, 2688, 1520},
      [PIC_2592x1944] = {0, 2592, 1944},
      [PIC_2592x1536] = {0, 2592, 1536},
      [PIC_2592x1520] = {0, 2592, 1520},
      [PIC_2448x2048] = {0, 2448, 2048},
      [PIC_1080P]     = {0, 1920, 1080},
      [PIC_1904x1520] = {0, 1904, 1520},
      [PIC_1280X1024] = {0, 1280, 1024},
      [PIC_1280X800]  = {0, 1280, 800},
      [PIC_720P]      = {0, 1280, 720},
      [PIC_D1_PAL]    = {0, 720, 576},
      [PIC_D1_NTSC]   = {0, 720, 480},
      [PIC_640P]      = {0, 640, 640},
      [PIC_512P]      = {0, 640, 512},
      [PIC_360P]      = {0, 640, 360},
      [PIC_400P]      = {0, 400, 400},
      [PIC_288P]      = {0, 384, 288},
      [PIC_CIF]       = {0, 352, 288},
};          
#define PIC_WH(e,_w,_h) do {\
  _w = __pic_wh[e].w; _h = __pic_wh[e].h;\
  }while(0)

#define PT_VENC(t) \
            (t == GSF_ENC_H264)? PT_H264:\
            (t == GSF_ENC_H265)? PT_H265:\
            (t == GSF_ENC_JPEG)? PT_JPEG:\
            (t == GSF_ENC_MJPEG)? PT_MJPEG:\
            PT_H264

//////////////////////////////////////////////////////////////////

//resolution;
static gsf_resolu_t vores;
#define vo_res_set(_w, _h) do{vores.w = _w; vores.h = _h;}while(0)
int vo_res_get(gsf_resolu_t *res) { *res = vores; return 0;}

//layout;
static gsf_layout_t voly;
int vo_ly_set(int ly) {voly.layout = ly; return 0;}
int vo_ly_get(gsf_layout_t *ly) { *ly = voly; return 0;}

static gsf_mpp_vpss_t *p_vpss = NULL;
static gsf_venc_ini_t *p_venc_ini = NULL;
static gsf_mpp_cfg_t  *p_cfg = NULL;


//second sdp hook, fixed venc cfg;
#define TH1280 1

#if TH1280
#warning "second = 5, it's TH1280"
//1: 1920x1080; 2: 640x512; -: 1280x1024
#define SECOND_WIDTH(second) ((second) == 1?1920:(second) == 2?640:1280)
#define SECOND_HEIGHT(second) ((second) == 1?1080:(second) == 2?512:1024)
#define SECOND_HIRES(second) ((second) == 1?PIC_1080P:(second) == 2?PIC_512P:PIC_1280X1024)  
#define SECOND_LORES(second) ((second) == 1?PIC_640P :(second) == 2?PIC_512P:PIC_1280X1024)
#else
#warning "second = 5, it's TH640"
//1: 1920x1080; 2: 640x512; -: 640x512
#define SECOND_WIDTH(second) ((second) == 1?1920:(second) == 2?640:640)
#define SECOND_HEIGHT(second) ((second) == 1?1080:(second) == 2?512:512)
#define SECOND_HIRES(second) ((second) == 1?PIC_1080P:(second) == 2?PIC_512P:PIC_512P)  
#define SECOND_LORES(second) ((second) == 1?PIC_640P :(second) == 2?PIC_512P:PIC_512P)
#endif

int venc_fixed_sdp(int ch, int i, gsf_sdp_t *sdp)
{
  //for test;
  if(channel3 && ch == 2)
  {
    sdp->venc.width = 1920;
    sdp->venc.height = 1080;
    sdp->venc.bitrate = 4000;
    sdp->venc.fps = 30;
    return 0;
  }
  ///////////
  
  if(p_cfg->snscnt == 1 && ch != 1)
  {
    return -1;
  }
  else if(p_cfg->snscnt == 2 && ch != 2)  
  {
    return -1;
  }

  if(p_cfg->second)
  {
    sdp->audio_shmid = -1;
    if(i == 0 || i == 2) // main 
    {
      sdp->venc.width = SECOND_WIDTH(p_cfg->second);
      sdp->venc.height = SECOND_HEIGHT(p_cfg->second);
      sdp->venc.bitrate = (SECOND_WIDTH(p_cfg->second)>640)?8000:4000;
      sdp->venc.fps = p_cfg->fps; // fps: venc = vi;
    }
    else // sub
    {
      sdp->venc.width = (SECOND_WIDTH(p_cfg->second)>640)?640:640;
      sdp->venc.height = (SECOND_WIDTH(p_cfg->second)>640)?360:512;
      sdp->venc.bitrate = (SECOND_WIDTH(p_cfg->second)>640)?2000:2000;
      sdp->venc.fps = p_cfg->fps; // fps: venc = vi;
    }
    return 0; 
  }
  
  return -1;
}

int venc_start(int start)
{
  int ret = 0, i = 0, j = 0, k = 0;
  
  gsf_mpp_recv_t st = {
    .s32Cnt = 0,  
    .VeChn = {0,},
    .uargs = NULL,
    .cb = gsf_venc_recv,
  };
  
  if(!start)
  {
    printf("stop >>> gsf_mpp_venc_dest()\n");
    gsf_mpp_venc_dest();
  }
  
  for(i = 0; i < p_venc_ini->ch_num; i++)
  for(j = 0; j < GSF_CODEC_VENC_NUM; j++)
  {
    //warning: only one venc[];
    if(!codec_ipc.venc[j].en)
      continue;

    gsf_mpp_venc_t venc = {
      .VencChn    = i*GSF_CODEC_VENC_NUM+j,
      .srcModId   = HI_ID_VPSS,
      .VpssGrp    = i,      
      .VpssChn    = (p_vpss[i].enable[j])?j:0,
      .enPayLoad  = PT_VENC(codec_ipc.venc[j].type),
      .enSize     = PIC_WIDTH(codec_ipc.venc[j].width, codec_ipc.venc[j].height),
      .enRcMode   = codec_ipc.venc[j].rcmode,
      .u32Profile = codec_ipc.venc[j].profile,
      .bRcnRefShareBuf = HI_TRUE,
      .enGopMode  = VENC_GOPMODE_NORMALP,
      .u32FrameRate = codec_ipc.venc[j].fps,
      .u32Gop       = codec_ipc.venc[j].gop,
      .u32BitRate   = codec_ipc.venc[j].bitrate,
      .u32LowDelay   = codec_ipc.venc[j].lowdelay,
    };

    //if(p_cfg->second && i == 1)
    {
      gsf_sdp_t sdp;
      if(venc_fixed_sdp(i, j, &sdp) == 0)
      {
        venc.enSize = PIC_WIDTH(sdp.venc.width, sdp.venc.height);
        venc.u32BitRate = sdp.venc.bitrate;
        venc.u32FrameRate = sdp.venc.fps;
      }
    }
    
    if(channel3 && i == 2)
    {
      venc.VpssGrp    = -1;
      venc.VpssChn    = -1;
      
      gsf_sdp_t sdp;
      if(venc_fixed_sdp(i, j, &sdp) == 0)
      {
        venc.enSize = PIC_WIDTH(sdp.venc.width, sdp.venc.height);
        venc.u32BitRate = sdp.venc.bitrate;
        venc.u32FrameRate = sdp.venc.fps;
      }
    }
    if(channel3 && i != 2)
    {  
      continue; // only one channel3;
    }

    int w = 0, h = 0;
    PIC_WH(venc.enSize, w, h);
      
    if(!start)
    {
      ret = gsf_mpp_venc_stop(&venc);
      printf("stop >>> ch:%d, st:%d, VencChn:%d, enSize:%d[%dx%d], ret:%d\n"
            , i, j, venc.VencChn, venc.enSize, w, h, ret);
    }
    else
    {
      ret = gsf_mpp_venc_start(&venc);
      printf("start >>> ch:%d, st:%d, VencChn:%d, enSize:%d[%dx%d], ret:%d\n"
            , i, j, venc.VencChn, venc.enSize, w, h, ret);
    }
    
    if(!start)
      continue;
      
    if(ret!=0)
      continue;  
      
    if(codec_ipc.venc[j].type != GSF_ENC_JPEG)
    {
      st.VeChn[st.s32Cnt] = venc.VencChn;
      st.s32Cnt++;
    }
    
    if(0 == j)//for each channel;
    {
      // refresh rgn for st_num+1(JPEG);
      for(k = 0; k < GSF_CODEC_OSD_NUM; k++)
      {
        if(codec_ipc.osd[k].en)
          gsf_rgn_osd_set(i, k, &codec_ipc.osd[k]);  
        
        if(codec_ipc.osd[k].type == 1)
          gsf_venc_set_osd_time_idx(i, (codec_ipc.osd[k].en)?k:-1, codec_ipc.osd[k].point[0], codec_ipc.osd[k].point[1]);
      }  
      for(k = 0; k < GSF_CODEC_VMASK_NUM; k++)
      {
        if(codec_ipc.vmask[k].en)
          gsf_rgn_vmask_set(i, k, &codec_ipc.vmask[k]);
      }
    }  
  }
  
  if(!start)
    return 0;
    
  // recv start;
  if(st.s32Cnt > 0)
  {
    printf("start >>> gsf_mpp_venc_recv s32Cnt:%d\n", st.s32Cnt);
    gsf_mpp_venc_recv(&st);
  }
  return 0;
}

#define I_VIP_VICH_VPG_EN0_EN1(_i, _vip, _vich, _vpg, _en0, _en1, _sz0, _sz1) do{ \
      vpss[_i].VpssGrp=_vpg; vpss[_i].ViPipe=_vip; vpss[_i].ViChn=_vich;\
      vpss[_i].enable[0]=_en0;vpss[_i].enable[1]=_en1;\
      vpss[_i].enSize[0]=_sz0;vpss[_i].enSize[1]=_sz1;}while(0)
      
#if defined(GSF_CPU_3519d)

void mpp_ini_3519d(gsf_mpp_cfg_t *cfg, gsf_rgn_ini_t *rgn_ini, gsf_venc_ini_t *venc_ini, gsf_mpp_vpss_t *vpss)
{
  char* chipid = sstat_chipid(); //libcomm.so
  char* token = strstr(cfg->type, "_");
  
  if(token)
  {
    char board[32] = {0}; 
    sscanf(token+1, "%s", board);
    sprintf(cfg->type, "%s_%s", chipid, board);
  }
  else
  {
    sprintf(cfg->type, "%s", chipid);
  }
  
  printf("@@@@@@ %s @@@@@@\n", cfg->type);
  
  if(strstr(cfg->snsname, "os04a10") || strstr(cfg->snsname, "imx664"))
  {
    // os04a10-0-0-4-30
    if(strstr(cfg->type, "3516d500"))
    {
      cfg->lane = (cfg->snscnt>1)?2:0; cfg->wdr = 0; cfg->res = 4; cfg->fps = 30;
      cfg->slave = 0;
    }
    else 
    {
      cfg->lane = (cfg->snscnt>2)?2:0; cfg->wdr = 0; cfg->res = 4; cfg->fps = 30;
      cfg->slave = 0;
    }

    if(stitch)
    {
      cfg->slave = 1;
      rgn_ini->ch_num = 1; rgn_ini->st_num = 1;
      venc_ini->ch_num = 1; venc_ini->st_num = 1;
      I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, (1-1), PIC_1080P, PIC_640P);
      return;
    }
    
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_2688x1520, PIC_640P);
    for(int i = 1; i < cfg->snscnt; i++)
    {
      I_VIP_VICH_VPG_EN0_EN1(i, i, 0, i, 1, 1, PIC_2688x1520, PIC_640P);
      rgn_ini->ch_num++;
      venc_ini->ch_num++;
    }
    if(/*cfg->snscnt == 1 &&*/ cfg->second)
    {
      if(cfg->snscnt == 2 && cfg->second == 1) // 2 sensor + bt1120;
      {
        cfg->lane = 2;
        cfg->slave = 0;
      }
      I_VIP_VICH_VPG_EN0_EN1(venc_ini->ch_num, venc_ini->ch_num, 0, venc_ini->ch_num, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
      rgn_ini->ch_num++;
      venc_ini->ch_num++;
    }
    return;
  }
  
  if(strstr(cfg->snsname, "imx568"))
  {
    // imx568-0-0-5-30
    if(strstr(cfg->type, "3516d500"))
    {
      cfg->lane = (cfg->snscnt>1)?2:0; cfg->wdr = 0; cfg->res = 5; cfg->fps = 30;
    }
    else 
    {
      cfg->lane = (cfg->snscnt>2)?2:0; cfg->wdr = 0; cfg->res = 5; cfg->fps = 30;
    }
        
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_2448x2048, PIC_640P);
    for(int i = 1; i < cfg->snscnt; i++)
    {
        I_VIP_VICH_VPG_EN0_EN1(i, i, 0, i, 1, 1, PIC_2448x2048, PIC_640P);
        rgn_ini->ch_num++;
        venc_ini->ch_num++;
    } 
    if(cfg->snscnt == 1 && cfg->second)
    {
        rgn_ini->ch_num = venc_ini->ch_num = 2;
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
    }
    return;
  }
  
  if(strstr(cfg->snsname, "imx482") || strstr(cfg->snsname, "imx662"))
  {
    cfg->lane = 0; cfg->wdr = 0; cfg->res = 2; cfg->fps = (codec_ipc.vi.fps>0)?codec_ipc.vi.fps:30;
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_1080P, PIC_640P);
    if(cfg->snscnt > 1)
    {
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, PIC_1080P, PIC_640P);
        rgn_ini->ch_num++;
        venc_ini->ch_num++;
    }
    else if(cfg->second)
    {
        rgn_ini->ch_num = venc_ini->ch_num = 2;
        rgn_ini->st_num = venc_ini->st_num = 2;
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
    }
    return;
  }
  
  if(strstr(cfg->snsname, "imx335") || strstr(cfg->snsname, "imx327"))
  {
    if(strstr(cfg->type, "3516d500"))
    {
      cfg->lane = (cfg->snscnt>1)?2:0; cfg->wdr = codec_ipc.vi.wdr; cfg->res = strstr(cfg->snsname, "imx335")?5:2; cfg->fps = 30;
    }
    else 
    {
      cfg->lane = 0; cfg->wdr = codec_ipc.vi.wdr; cfg->res = strstr(cfg->snsname, "imx335")?5:2; cfg->fps = 30;
      //cfg->lane = 2;
    }
    
    
    if(stitch)
    {
      rgn_ini->ch_num = 1; rgn_ini->st_num = 1;
      venc_ini->ch_num = 1; venc_ini->st_num = 1;
      I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, (1-1), PIC_1080P, PIC_640P);
      return;
    }
    
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_1080P, PIC_640P);
    if(cfg->snscnt > 1)
    {
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, PIC_1080P, PIC_640P);
        rgn_ini->ch_num++;
        venc_ini->ch_num++;
    }
    else if(cfg->second)
    {
        rgn_ini->ch_num = venc_ini->ch_num = 2;
        rgn_ini->st_num = venc_ini->st_num = 2;
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
    }
    return;
  }
  
  if(strstr(cfg->snsname, "yuv422ahd"))
  {
    cfg->lane = 0; cfg->wdr = 0; cfg->res = 2; cfg->fps = 30;
    
    rgn_ini->ch_num = 4; rgn_ini->st_num = 2;
    venc_ini->ch_num = 4; venc_ini->st_num = 2;
    
    //4CH-AHD
    I_VIP_VICH_VPG_EN0_EN1(0, 3, 0, 0, 1, 1, PIC_1080P, PIC_640P);
    I_VIP_VICH_VPG_EN0_EN1(1, 4, 0, 1, 1, 1, PIC_1080P, PIC_640P);
    I_VIP_VICH_VPG_EN0_EN1(2, 5, 0, 2, 1, 1, PIC_1080P, PIC_640P);
    I_VIP_VICH_VPG_EN0_EN1(3, 6, 0, 3, 1, 1, PIC_1080P, PIC_640P);
    
    //6CH-AHD
    if(cfg->snscnt > 1)
    {
      I_VIP_VICH_VPG_EN0_EN1(4, -1, 0, 4, 1, 1, PIC_1080P, PIC_640P);
      I_VIP_VICH_VPG_EN0_EN1(5, -1, 0, 5, 1, 1, PIC_1080P, PIC_640P);
      rgn_ini->ch_num = 6;
      venc_ini->ch_num= 6;
    }
    return;
  }
  
  if(strstr(cfg->snsname, "yuv422th640"))
  {
    cfg->lane = 0; cfg->wdr = 0; cfg->res = 0; cfg->fps = 60;
    
    if(stitch)
    {
      rgn_ini->ch_num = 1; rgn_ini->st_num = 1;
      venc_ini->ch_num = 1; venc_ini->st_num = 1;
      I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, (1-1), PIC_1080P, PIC_640P);
      return;
    }
    
    rgn_ini->ch_num = 4; rgn_ini->st_num = 1;
    venc_ini->ch_num = 4; venc_ini->st_num = 1;
    
    //4CH-th640
    I_VIP_VICH_VPG_EN0_EN1(0, 3, 0, 0, 1, (1-1), PIC_512P, PIC_512P);
    I_VIP_VICH_VPG_EN0_EN1(1, 4, 0, 1, 1, (1-1), PIC_512P, PIC_512P);
    I_VIP_VICH_VPG_EN0_EN1(2, 5, 0, 2, 1, (1-1), PIC_512P, PIC_512P);
    I_VIP_VICH_VPG_EN0_EN1(3, 6, 0, 3, 1, (1-1), PIC_512P, PIC_512P);
    
    return;
  }
  
  
  if(strstr(cfg->snsname, "yuv422cam"))
  {
    cfg->lane = 0; cfg->wdr = 0; cfg->res = 2; cfg->fps = 60;
    
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_1080P, PIC_640P);
    if(cfg->snscnt > 1)
    {
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, PIC_1080P, PIC_640P);
        rgn_ini->ch_num++;
        venc_ini->ch_num++;
    }
    else if(cfg->second)
    {
        rgn_ini->ch_num = venc_ini->ch_num = 2;
        rgn_ini->st_num = venc_ini->st_num = 2;
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
    }
    return;
  }
  
  if(strstr(cfg->snsname, "imx586"))
  {
    // imx586-0-0-48-5
    cfg->lane = 0; cfg->wdr = 0; cfg->fps =(codec_ipc.vi.fps>0)?codec_ipc.vi.fps:30;
    cfg->res  = (codec_ipc.vi.res>0)?codec_ipc.vi.res:8;
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1
            , (cfg->res==48)?PIC_8000x6000:/*(cfg->res==12)?PIC_4000x3000:*/PIC_3840x2160
            , PIC_1080P);
    if(cfg->snscnt > 1)
    {
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1
            , (cfg->res==48)?PIC_8000x6000:/*(cfg->res==12)?PIC_4000x3000:*/PIC_3840x2160
            , PIC_1080P);
        rgn_ini->ch_num++;
        venc_ini->ch_num++;
    }
    else if(cfg->second)
    {
        rgn_ini->ch_num = venc_ini->ch_num = 2;
        rgn_ini->st_num = venc_ini->st_num = 2;
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
    }
    return;
  }
  
  if(strstr(cfg->snsname, "pts911"))
  {
    cfg->lane = 0; cfg->wdr = 0; cfg->res = 1; cfg->fps = 24;
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_1280X800, PIC_640P);
    if(cfg->snscnt > 1)
    {
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, PIC_1280X800, PIC_640P);
        rgn_ini->ch_num++;
        venc_ini->ch_num++;
    }
    else if(cfg->second)
    {
        rgn_ini->ch_num = venc_ini->ch_num = 2;
        rgn_ini->st_num = venc_ini->st_num = 2;
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
    }
    return;
  }
  
  
  // os08a20-2-0-2-30
  if(codec_ipc.vi.res==2)
  {
    cfg->lane = 0; cfg->wdr = 0; cfg->res = 2; cfg->fps = (codec_ipc.vi.fps>0)?codec_ipc.vi.fps:30;  
    
    if(strstr(cfg->snsname, "os08a20"))
    {  
      cfg->lane = 2;//os08a20-2-0-2-30 
    }
    
    rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
    venc_ini->ch_num = 1; venc_ini->st_num = 2;
    I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_1080P, PIC_640P);
    if(cfg->snscnt > 1)
    {
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, PIC_1080P, PIC_640P);
        rgn_ini->ch_num++;
        venc_ini->ch_num++;
    }
    else if(cfg->second)
    {
        rgn_ini->ch_num = venc_ini->ch_num = 2;
        rgn_ini->st_num = venc_ini->st_num = 2;
        I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
    }
    return;
  }
  
  // os08a20-0-0-8-30
  cfg->lane = 0; cfg->wdr = codec_ipc.vi.wdr; cfg->res = 8; cfg->fps = (codec_ipc.vi.fps>0)?codec_ipc.vi.fps:30;
  rgn_ini->ch_num = 1; rgn_ini->st_num = 2;
  venc_ini->ch_num = 1; venc_ini->st_num = 2;
  
  #if 1 //maohw
  //I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_3840x2160, PIC_720P);
  I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, 1, PIC_3840x2160, PIC_1080P);
  #else
  I_VIP_VICH_VPG_EN0_EN1(0, 0, 0, 0, 1, (1-1), PIC_3840x2160, PIC_640P);
  //vpss[0].enable[2]= 1; vpss[0].enSize[2]= PIC_640P;
  #endif
  if(cfg->snscnt > 1)
  {
      I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, PIC_3840x2160, PIC_640P);
      rgn_ini->ch_num++;
      venc_ini->ch_num++;
  }
  else if(cfg->second)
  {
      rgn_ini->ch_num = venc_ini->ch_num = 2;
      rgn_ini->st_num = venc_ini->st_num = 2;
      I_VIP_VICH_VPG_EN0_EN1(1, 1, 0, 1, 1, 1, SECOND_HIRES(cfg->second), SECOND_LORES(cfg->second));
  }
}
#endif


int scene_start(void)
{
  int i = 0;
  char scene_ini[128] = {0};
  proc_absolute_path(scene_ini);

  #if defined(GSF_CPU_3519d)
    sprintf(scene_ini, "%s/../cfg/%s%s.ini", scene_ini, p_cfg->snsname, (p_cfg->aiisp)?"_hnr":"");
  #endif
 
  if(gsf_mpp_scene_start(scene_ini, codec_ipc.vi.wdr) <= 0)  //enable img;
  {
    #define GET_IMG(ch) \
      gsf_img_all_t *_img = (ch == 0)?&codec_ipc.img:\
      (ch == 1)?&codec_ipc.img1:\
      (ch == 2)?&codec_ipc.img2:&codec_ipc.img3;
    
    for(i = 0; i < p_cfg->snscnt; i++)
    {
      GET_IMG(i);
      printf("setimg i:%d, magic:0x%x to isp.\n", i, _img->magic);
      
      if(_img->magic == 0x55aa)
      {
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_CSC, &_img->csc);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_AE, &_img->ae);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_DEHAZE, &_img->dehaze);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_SHARPEN, &_img->sharpen);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_HLC, &_img->hlc);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_GAMMA, &_img->gamma);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_DRC, &_img->drc);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_LDCI, &_img->ldci);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_3DNR, &_img->_3dnr);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_LDC, &_img->ldc);
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_DIS, &_img->dis);
      }
      else 
      {
        _img->magic = 0x55aa;
        gsf_mpp_isp_ctl(i, GSF_MPP_ISP_CTL_IMG, _img);
      }
      
      printf("setscene i:%d, magic:0x%x to isp.\n", i, codec_ipc.scene[i].magic);
      if(codec_ipc.scene[i].magic == 0x55aa)
      {
        gsf_mpp_scene_ctl(i, GSF_MPP_SCENE_CTL_AE, &codec_ipc.scene[i].ae);
      }
      else 
      {
        codec_ipc.scene[i].magic = 0x55aa;
        gsf_mpp_scene_ctl(i, GSF_MPP_SCENE_CTL_ALL, &codec_ipc.scene[i]);
      }
    }
  }
}


int mpp_start(gsf_bsp_def_t *def)
{
    // init mpp;
    // -------------------  vi => vpss => venc  -------------------- //
    // channel: CH0        CH1        CH2         CH3         CH4    //
    // vi:      pipe0      pipe1      pipe2       pipe3       ...    //
    // vpss:    G0[0,1]    G1[0,1]    G2[0,1]     G3[0,1]     ...    //
    // venc:    V0 V1 S2   V3 V4 S5   V6 V7 S8    V9 V10 S11  ...    //
    // ------------------------------------------------------------- //
    int i = 0;
    static gsf_mpp_cfg_t cfg;
    static gsf_rgn_ini_t rgn_ini;
    static gsf_venc_ini_t venc_ini;
    static gsf_lens_ini_t lens_ini;
    static gsf_mpp_vpss_t vpss[GSF_CODEC_IPC_CHN];
    
    //only used sensor[0];
    strcpy(cfg.snsname, def->board.sensor[0]);
    cfg.snscnt = def->board.snscnt;
    strcpy(cfg.type, def->board.type);
    cfg.dis = codec_ipc.vi.dis;
    stitch = codec_ipc.vi.avs;

    do{
      #if defined(GSF_CPU_3519d)
      {
        cfg.second = def->board.second;
        cfg.aiisp = codec_ipc.vi.hnr;
        warn("codec_ipc.vi.hnr:%d\n", codec_ipc.vi.hnr);
        mpp_ini_3519d(&cfg, &rgn_ini, &venc_ini, vpss);
      }
      #else
      {
        #error "error unknow gsf_mpp_cfg_t."
      }
      #endif
      //SECOND-UVC
      if(cfg.second == 4)
      {
        I_VIP_VICH_VPG_EN0_EN1(1, -1, 0, (1+0), 1, 0, SECOND_HIRES(cfg.second), SECOND_LORES(cfg.second));
      }
      
    }while(0);
    
    p_venc_ini = &venc_ini;
    p_vpss     = vpss;
    p_cfg      = &cfg;
    
    char home_path[256] = {0};
    proc_absolute_path(home_path);
    sprintf(home_path, "%s/../", home_path);
    printf("home_path:[%s]\n", home_path);

    gsf_mpp_cfg(home_path, &cfg);
    
    lens_ini.ch_num = 1; // lens number;
    strncpy(lens_ini.sns, cfg.snsname, sizeof(lens_ini.sns)-1);
    strncpy(lens_ini.board, def->board.type, sizeof(lens_ini.board)-1);
    gsf_lens_init(&lens_ini);

    // vi start;
    printf("vi.lowdelay:%d, aiisp:%d, venc_ini.ch_num:%d\n", codec_ipc.vi.lowdelay, cfg.aiisp, venc_ini.ch_num);
    gsf_mpp_vi_t vi = {
        .bLowDelay = codec_ipc.vi.lowdelay,//HI_TRUE,//HI_FALSE,
        .u32SupplementConfig = 0,
        .stStitchGrpAttr = {0}, // hi_vi_stitch_grp_attr
        .venc_pic_size = {PIC_3840x2160, PIC_1080P}, //vpss_chn_attr
    };

    //re-set vpss output size;
    vi.venc_pic_size[0] = p_vpss[0].enSize[0]; //vpss_chn_attr
    vi.venc_pic_size[1] = p_vpss[0].enSize[1]; //vpss_chn_attr
    
    if(stitch)
    {
      vi.stStitchGrpAttr.stitch_en = HI_TRUE;
      if(cfg.snscnt == 2)
      {
        vi.stStitchGrpAttr.pipe_num = 2;
      }
      else if(cfg.snscnt == 3)
      {
        vi.stStitchGrpAttr.pipe_num = 3;
      }
      else 
      {
        vi.stStitchGrpAttr.pipe_num = 4;
      }
    }
    
    gsf_mpp_vi_start(&vi);
    
    #if 1 //maohw
    #warning "=== Enable lens start() === "
    {
      //ttyAMA2: Single channel baseboard, ttyAMA4: double channel baseboard;
      char uart_name[32] = {0};
	    sprintf(uart_name, "/dev/%s", codec_ipc.lenscfg.uart);
	    gsf_lens_start(0, uart_name);
  	}
  	#else
    #warning "=== Disable lens start() === "
  	#endif
    
    // vpss start;
    {
      for(i = 0; i < venc_ini.ch_num; i++)
      {
        gsf_mpp_vpss_start(&vpss[i]);
      }
    }
    
    scene_start();
    
    if(channel3)
    {
      rgn_ini.ch_num++;
      venc_ini.ch_num++;
    }
    
    //internal-init rgn, venc;
    gsf_rgn_init(&rgn_ini);
    gsf_venc_init(&venc_ini);
    
    return 0;
}

#define AIO_TEST 0

#define AU_PT(gsf) \
        (gsf == GSF_ENC_AAC)?PT_AAC:\
        (gsf == GSF_ENC_G711A)?PT_G711A:\
        PT_G711U

int vo_start()
{
    //aenc;
    if( codec_ipc.aenc.en)
    {
      gsf_mpp_aenc_t aenc = {
        .AeChn = 0,
        .enPayLoad = AU_PT(codec_ipc.aenc.type),
        .adtype = 0, // 0:INNER, 1:I2S, 2:PCM;
        .stereo = (codec_ipc.aenc.type == GSF_ENC_AAC)?1:0, 
        //.stereo = codec_ipc.aenc.stereo,
        .sp = codec_ipc.aenc.sprate*1000, //sampleRate
        .br = 0,    //bitRate;
        .uargs = NULL,
        .cb = gsf_aenc_recv,
      };
      
      //audio test
      #if AIO_TEST
      gsf_mpp_audio_start(NULL);
      #else
      gsf_mpp_audio_start(&aenc);
      #endif
    }

    if(codec_ipc.vo.intf < 0)
    {
      printf("vo.intf: %d\n", codec_ipc.vo.intf);
      return 0;
    }
    
    // start vo;
    {
      int inf = VO_INTF_HDMI;
      
      int sync = 
            (codec_ipc.vo.sync == 5)?HI_VO_OUT_USER: 
            (codec_ipc.vo.sync == 4)?HI_VO_OUT_1080P30:
            (codec_ipc.vo.sync == 3)?VO_OUTPUT_7680x4320_30:
            (codec_ipc.vo.sync == 2)?VO_OUTPUT_3840x2160_60:
            (codec_ipc.vo.sync == 1)?VO_OUTPUT_3840x2160_30:
            VO_OUTPUT_1080P60;

      #if defined(GSF_CPU_3519d)
      inf = (sync == HI_VO_OUT_USER)?HI_VO_INTF_BT656:HI_VO_INTF_BT1120;
      #endif

      printf("codec_ipc.vo.sync:%d\n", codec_ipc.vo.sync);
      gsf_mpp_vo_start(VODEV_HD0, inf, sync, 0);
      
      int ly = VO_LAYOUT_1MUX;

      ly = (p_cfg->second)?VO_LAYOUT_2MUX:p_cfg->snscnt;
      
      //for AHD;
      ly = (sync == HI_VO_OUT_USER)?VO_LAYOUT_4MUX: //ahd_dvr;
           (sync == HI_VO_OUT_1080P30)?VO_LAYOUT_1MUX://ahd_cam;
           ly;
      
      if(stitch)
      {
        //stitch layout;
        //ly = VO_LAYOUT_1X2;
          ly = VO_LAYOUT_1MUX;
      }
      
      gsf_mpp_vo_layout(VOLAYER_HD0, ly, NULL);
      vo_ly_set(ly);
      
      gsf_mpp_fb_start(VOFB_GUI, sync, 0);
      
      //win0;
      gsf_mpp_vo_src_t src0 = {0, 0};
      gsf_mpp_vo_bind(VOLAYER_HD0, 0, &src0);
      
      if(ly == VO_LAYOUT_2MUX)
      {
	  	#if 1 //left-right;
        gsf_mpp_vo_src_t src1 = {1, 0};
        gsf_mpp_vo_bind(VOLAYER_HD0, 1, &src1);
        
        //win1;
        if(p_cfg->second)
    	  {
    	    gsf_sdp_t sdp;
          RECT_S rect = {20, 0, 640, 512};
          if(venc_fixed_sdp(1, 0, &sdp) == 0)
          {
            rect_w = sdp.venc.width;
            rect_h = sdp.venc.height;
          }
          gsf_mpp_vo_aspect(VOLAYER_HD0, 1, &rect);
        }
        #else //one on one;
        gsf_mpp_vo_src_t src1 = {1, 0};
        gsf_mpp_vo_bind(VOLAYER_HD0, 1, &src1);
        
        if(p_cfg->second)
        {
          RECT_S vo_0 = {0, 0, 1920, 1080};
          gsf_mpp_vo_rect(VOLAYER_HD0, 0, &vo_0, 0); // vo_0 for sensor; 
          
          //RECT_S vo_1 = {1920-640-100, 1080-512-100, 640, 512};
          RECT_S vo_1 = {(1920-1280)/2, (1080-720)/2, 1280, 720};
          gsf_mpp_vo_rect(VOLAYER_HD0, 1, &vo_1, 1); // vo_1 for lwir;
        }
		  #endif
      }
      else if(ly > VO_LAYOUT_2MUX && ly < VO_LAYOUT_2X4)
      for(int i = 1; i < ly; i++)
      {
        //win1 win2 win3;
        gsf_mpp_vo_src_t src1 = {i, 1};//VpssGrp, VpssChn;
        gsf_mpp_vo_bind(VOLAYER_HD0, i, &src1);
      }
      
      if(sync == VO_OUTPUT_1080P60 || sync == HI_VO_OUT_1080P30)
        vo_res_set(1920, 1080);
      else if(sync == HI_VO_OUT_USER)  
        vo_res_set(1280, 720);
      else
        vo_res_set(3840, 2160);
    }

    return 0;
}




// osd msg;
static int voice_recv(char *msg, int size, int err)
{
  return gsf_mpp_ao_send_pcm(0, 0, 0, msg, size);
}




int main_start(gsf_bsp_def_t *bsp_def)
{
    mpp_start(bsp_def);

    venc_start(1);
    
    vo_start();
    
    #if !AIO_TEST // audio test;
    extern int vdec_start();
    if(vdec_start() < 0)
    {
      if(p_venc_ini->ch_num >= 4)
      {
        //6CHN-AHD
        gsf_mpp_ao_bind(SAMPLE_AUDIO_INNER_AO_DEV, 0, 0, 0);
      }
      else 
      {
        void* voice_pull = nm_pull_listen(GSF_IPC_VOICE, voice_recv);
        gsf_mpp_ao_bind(SAMPLE_AUDIO_INNER_AO_DEV, 0, -1, 0);
      }
    }
    #endif
    
    //flip&mirror;
    if(codec_ipc.vi.flip)
    {  
      gsf_mpp_img_flip_t flip;
      flip.bFlip = codec_ipc.vi.flip;
      flip.bMirror = codec_ipc.vi.flip;
      gsf_mpp_isp_ctl(0, GSF_MPP_ISP_CTL_FLIP, &flip);
    }
    //dis;
    //if(0)
	  if(codec_ipc.vi.dis)
    {
      gsf_mpp_img_dis_t dis;
      
      if(codec_ipc.vi.dis == 1)
      {
        dis.bEnable = 1;
        dis.enMode = HI_DIS_MODE_6_DOF_GME;
        dis.enPdtType = HI_DIS_PDT_TYPE_RECORDER;
      }
      else if(codec_ipc.vi.dis == 2)
      {
        dis.bEnable = 1;
        dis.enMode = HI_DIS_MODE_GYRO;
        dis.enPdtType = HI_DIS_PDT_TYPE_DV;
      }
      printf("GSF_MPP_ISP_CTL_DIS bEnable: %d, enMode: %d, enPdtType: %d\n", dis.bEnable, dis.enMode, dis.enPdtType);
      gsf_mpp_isp_ctl(0, GSF_MPP_ISP_CTL_DIS, &dis);
    }
    
    if(strstr(p_cfg->snsname, "imx586") && p_cfg->res == 12)
    {
      hi_vpss_crop_info stcrop;
      stcrop.enable = 1;
      stcrop.crop_mode = OT_COORD_ABS;
      stcrop.crop_rect.x = HI_ALIGN_UP((4000-3840)/2, 2);
      stcrop.crop_rect.y = HI_ALIGN_UP((3000-2160)/2, 2);
      stcrop.crop_rect.width = 3840;
      stcrop.crop_rect.height = 2160;
      gsf_mpp_vpss_ctl(0, GSF_MPP_VPSS_CTL_CROP, &stcrop);
    }
    
    return 0;
}

int dzoom_plus = 0;

int main_loop(void)
{
    usleep(10*1000);
    
    //6CHN-AHD
    if(p_venc_ini->ch_num >= 6)
    {
      for(int i = 0; i < 2; i++)
      {
        VIDEO_FRAME_INFO_S stFrameInfo;
        if(gsf_mpp_vi_get(i, 0, &stFrameInfo, -1) == 0)
        {
          gsf_mpp_vpss_send(4+i, 0, &stFrameInfo, 100);
          gsf_mpp_vi_release(i, 0, &stFrameInfo);
        }
      }
    }
    
    //SECOND-UVC
    if(p_cfg->second == 4)
    {
      static int find_uvc = 0;
      if(!find_uvc)
      {
        for(int i = 0; i < 10; i++)
        {
          if(access("/dev/video0", 0) == 0)
          {
            find_uvc = 1;
            printf("@@@ find_uvc ok @@@\n");
            sleep(3);
            break;
          }
          sleep(1);
        }
      }

      if(find_uvc)
      {
        VIDEO_FRAME_INFO_S stFrameInfo;
        
        static float cnt = 0;
        static struct timespec ts1, ts2;  
        clock_gettime(CLOCK_MONOTONIC, &ts2);
        
        if(gsf_mpp_uvc_get(0, 0, &stFrameInfo, -1) == 0)
        {
          cnt++;
          
          if(1)
          {
            struct timespec ts1, ts2;  
            clock_gettime(CLOCK_MONOTONIC, &ts1);
            #if 1
            gsf_mpp_vpss_send(1+0, 0, &stFrameInfo, 0);
            gsf_mpp_uvc_release(0, 0, &stFrameInfo);
            #endif       
            clock_gettime(CLOCK_MONOTONIC, &ts2);
            int cost = (ts2.tv_sec*1000 + ts2.tv_nsec/1000000) - (ts1.tv_sec*1000 + ts1.tv_nsec/1000000);
            if(cost > 20)
            {
              printf("gsf_mpp_vpss_send cost:%d ms\n", cost);
            }
          }  
        }
        
        float cost = (ts2.tv_sec*1000 + ts2.tv_nsec/1000000) - (ts1.tv_sec*1000 + ts1.tv_nsec/1000000);
        if(cost >= 1000)
        {
          float fps = 1000.0/(cost/cnt);
          printf("%s uvc_fps: %0.2f\n", (fps<20)?"@@@":"", fps);
          ts1 = ts2;
          cnt = 0;
        }
      }
    }
    
    #if defined(__TEST_ASPECT__)
    hi_aspect_ratio aspect;
    aspect.mode = OT_ASPECT_RATIO_AUTO;
    aspect.bg_color = 0xff0000;
    gsf_mpp_vpss_ctl(0, GSF_MPP_VPSS_CTL_ASPECT, &aspect);
    printf("GSF_MPP_VPSS_CTL_ASPECT ASPECT_RATIO_AUTO\n");
    sleep(6);
    
    aspect.mode = OT_ASPECT_RATIO_NONE;
    aspect.bg_color = 0xff0000;
    printf("GSF_MPP_VPSS_CTL_ASPECT ASPECT_RATIO_NONE\n");
    gsf_mpp_vpss_ctl(0, GSF_MPP_VPSS_CTL_ASPECT, &aspect);
    sleep(6);
    #endif

    //#define __TEST_DIS__
    #if defined(__TEST_DIS__)
    gsf_mpp_img_dis_t dis;
    
    sleep(10);
    
    dis.bEnable = 0;
    //dis.enMode = HI_DIS_MODE_6_DOF_GME;
    //dis.enPdtType = HI_DIS_PDT_TYPE_RECORDER;
    dis.enMode = HI_DIS_MODE_GYRO;
    dis.enPdtType = HI_DIS_PDT_TYPE_DV;
    gsf_mpp_isp_ctl(0, GSF_MPP_ISP_CTL_DIS, &dis);
    printf("GSF_MPP_ISP_CTL_DIS bEnable: %d, enMode: %d, enPdtType: %d\n", dis.bEnable, dis.enMode, dis.enPdtType);
    sleep(10);
    
    dis.bEnable = 1;
    //dis.enMode = HI_DIS_MODE_6_DOF_GME;
    //dis.enPdtType = HI_DIS_PDT_TYPE_RECORDER;
    dis.enMode = HI_DIS_MODE_GYRO;
    dis.enPdtType = HI_DIS_PDT_TYPE_DV;
    gsf_mpp_isp_ctl(0, GSF_MPP_ISP_CTL_DIS, &dis);
    printf("GSF_MPP_ISP_CTL_DIS bEnable: %d, enMode: %d, enPdtType: %d\n", dis.bEnable, dis.enMode, dis.enPdtType);
    sleep(20);
    #endif
    
    {
      #define ZOOM_STEPS 100
      #define STEP_X  (MAX_W-MIN_W)/ZOOM_STEPS/2
      #define STEP_Y  (MAX_H-MIN_H)/ZOOM_STEPS/2
      
      static int MAX_W = 0;//3840;
      static int MAX_H = 0;//2160;
      static int MIN_W = 0;//MAX_W/4;
      static int MIN_H = 0;//MAX_H/4;
      static int cnt = 0, vpssGrp = 0;
      if(!MAX_W)
      {
        hi_vpss_grp_attr grp_attr = {0};
        gsf_mpp_vpss_ctl(vpssGrp, GSF_MPP_VPSS_CTL_ATTR, &grp_attr);
        MAX_W = grp_attr.max_width;
        MAX_H = grp_attr.max_height;
        MIN_W = MAX_W/3.0;
        MIN_H = MAX_H/3.0;
      }
      
      if(dzoom_plus > 0)
      {
        if(cnt < ZOOM_STEPS-1)
          cnt++;
      }
      else if(dzoom_plus < 0)
      {
        if(cnt > 0)
          --cnt;
      }
      if(dzoom_plus)
      {
        int step = cnt%ZOOM_STEPS;
        hi_vpss_crop_info stcrop;
        stcrop.enable = step?1:0;
        stcrop.crop_mode = OT_COORD_ABS;
        stcrop.crop_rect.x = HI_ALIGN_UP((int)step*STEP_X, 2);
        stcrop.crop_rect.y = HI_ALIGN_UP((int)step*STEP_Y, 2);
        stcrop.crop_rect.width = HI_ALIGN_UP((int)(MAX_W/2 - stcrop.crop_rect.x)*2, 2);
        stcrop.crop_rect.height = HI_ALIGN_UP((int)(MAX_H/2 - stcrop.crop_rect.y)*2, 2);
        gsf_mpp_vpss_ctl(vpssGrp, GSF_MPP_VPSS_CTL_CROP, &stcrop);
      }
    }
}



#endif //#if defined(GSF_CPU_3519d)