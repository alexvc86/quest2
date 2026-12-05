#pragma once
#include "cinema.h"
// Stereo environment; video remains a direct compositor surface.
struct Environment {
 struct Eye {XrSwapchain swapchain=XR_NULL_HANDLE;GLuint depth=0;int w=0,h=0;std::vector<XrSwapchainImageOpenGLESKHR> images;};
 Eye eyes[2]; GLuint program=0,fbo=0,vao=0,nebula=0;Cinema cinema;
 XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
 XrCompositionLayerProjectionView projections[2]={{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
 float color[51*3];
 static GLuint shader(GLenum type,const char* source){GLuint s=glCreateShader(type);glShaderSource(s,1,&source,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char msg[2048];glGetShaderInfoLog(s,sizeof(msg),nullptr,msg);glDeleteShader(s);throw std::runtime_error(std::string("Environment shader: ")+msg);}return s;}
 Environment(){for(int i=0;i<51;i++){color[i*3]=.12f;color[i*3+1]=.32f;color[i*3+2]=.75f;}}
 void init(XrInstance instance,XrSystemId system,XrSession session,XrSpace space,JNIEnv* env,jobject activity){
  const char* vs=R"(#version 300 es
  precision highp float;
  out vec2 uv;
  void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.-1.,0.,1.);})";
  std::string fs=std::string("#version 300 es\nprecision highp float;\n")+kStripGlsl+R"(
  in vec2 uv;out vec4 frag;
  uniform vec4 fov,rotation,screenRotation;
  uniform vec3 eye,screenCenter;
  uniform vec4 settings; // environment, intensity, width, height
  uniform float curve;uniform int haloOnly;uniform sampler2D sky;
  vec3 rotateQ(vec4 q,vec3 p){return p+2.*cross(q.xyz,cross(q.xyz,p)+q.w*p);}
  void main(){
   vec3 rd=normalize(rotateQ(rotation,vec3(mix(fov.x,fov.y,uv.x),mix(fov.z,fov.w,uv.y),-1.)));
   vec3 col=vec3(0.);
   if(settings.x>.5&&settings.x<1.5&&haloOnly==0){
    vec2 sphere=vec2(atan(rd.x,-rd.z)/6.2831853+.5,.5-asin(clamp(rd.y,-1.,1.))/3.14159265);
    float seam=smoothstep(0.,.04,min(sphere.x,1.-sphere.x));
    float pole=smoothstep(0.,.07,min(sphere.y,1.-sphere.y));
    col=mix(vec3(.001,.002,.006),texture(sky,sphere).rgb*.65,seam*pole);
   }
   // Screen-space light pool on a plane just behind the compositor screen.
   if(settings.x<1.5&&(settings.x>.5||haloOnly==1)){
    vec4 inv=vec4(-screenRotation.xyz,screenRotation.w);
    vec3 o=rotateQ(inv,eye-screenCenter),d=rotateQ(inv,rd);
    float t=-1.;vec2 p=vec2(0.);
    if(curve>.001){
     float radius=settings.z/(curve*1.6);float back=max(.18,settings.z*.06);vec2 oc=vec2(o.x,o.z-radius),dc=d.xz;
     float a=dot(dc,dc),b=dot(oc,dc),disc=b*b-a*(dot(oc,oc)-(radius+back)*(radius+back));
     if(disc>=0.&&a>.00001){t=(-b+sqrt(disc))/a;vec3 hit=o+t*d;p=vec2(atan(hit.x,radius-hit.z)*radius,hit.y);}
    }else if(d.z<-.00001){t=(-back-o.z)/d.z;p=(o+t*d).xy;}
    if(t>0.){
     vec2 halfSize=settings.zw*.5;
     vec2 outside=max(abs(p)-halfSize,vec2(0.));
     float dist=length(outside);
     float glow=.9*exp(-dist/(settings.z*.03))+.55*exp(-dist/(settings.z*.12));
     float edge=max(abs(p.x)/halfSize.x,abs(p.y)/halfSize.y);
     float rim=(1.-smoothstep(1.008,1.02,edge))*step(1.,edge);
     col+=rimColor(p,halfSize)*min(1.,settings.y*glow*1.6)+vec3(.06)*rim;
    }
   }
   frag=vec4(col,1.);
  })";
  GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs.c_str());program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);GLint ok;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Environment shader link failed");
  glGenFramebuffers(1,&fbo);glGenVertexArrays(1,&vao);
  jclass cls=env->GetObjectClass(activity);jobject bitmap=env->CallObjectMethod(activity,env->GetMethodID(cls,"loadNebula","()Landroid/graphics/Bitmap;"));env->DeleteLocalRef(cls);
  AndroidBitmapInfo info{};void* pixels=nullptr;if(!bitmap||AndroidBitmap_getInfo(env,bitmap,&info)!=ANDROID_BITMAP_RESULT_SUCCESS||info.format!=ANDROID_BITMAP_FORMAT_RGBA_8888||info.stride!=info.width*4||AndroidBitmap_lockPixels(env,bitmap,&pixels)!=ANDROID_BITMAP_RESULT_SUCCESS)throw std::runtime_error("Cannot load nebula texture");
  glGenTextures(1,&nebula);glBindTexture(GL_TEXTURE_2D,nebula);glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8_ALPHA8,info.width,info.height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);AndroidBitmap_unlockPixels(env,bitmap);env->DeleteLocalRef(bitmap);
  glGenerateMipmap(GL_TEXTURE_2D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  cinema.init(env,activity,shader);
  uint32_t count=0;XR(xrEnumerateViewConfigurationViews(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&count,nullptr));
  if(count!=2)throw std::runtime_error("Expected stereo views");
  std::vector<XrViewConfigurationView> views(count,{XR_TYPE_VIEW_CONFIGURATION_VIEW});XR(xrEnumerateViewConfigurationViews(instance,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,count,&count,views.data()));
  uint32_t formatsCount;XR(xrEnumerateSwapchainFormats(session,0,&formatsCount,nullptr));std::vector<int64_t> formats(formatsCount);XR(xrEnumerateSwapchainFormats(session,formatsCount,&formatsCount,formats.data()));
  if(std::find(formats.begin(),formats.end(),GL_SRGB8_ALPHA8)==formats.end())throw std::runtime_error("Environment requires sRGB swapchain");
  for(int i=0;i<2;i++){auto& e=eyes[i];e.w=std::min(1024u,views[i].recommendedImageRectWidth);e.h=std::min(1024u,views[i].recommendedImageRectHeight);XrSwapchainCreateInfo sw{XR_TYPE_SWAPCHAIN_CREATE_INFO};sw.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;sw.format=GL_SRGB8_ALPHA8;sw.sampleCount=1;sw.width=e.w;sw.height=e.h;sw.faceCount=1;sw.arraySize=1;sw.mipCount=1;XR(xrCreateSwapchain(session,&sw,&e.swapchain));uint32_t n;XR(xrEnumerateSwapchainImages(e.swapchain,0,&n,nullptr));e.images.resize(n,{XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});XR(xrEnumerateSwapchainImages(e.swapchain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(e.images.data())));}
  layer.space=space;layer.viewCount=2;layer.views=projections;LOG("Environment ready: %dx%d per eye",eyes[0].w,eyes[0].h);
  for(auto& eye:eyes){glGenRenderbuffers(1,&eye.depth);glBindRenderbuffer(GL_RENDERBUFFER,eye.depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,eye.w,eye.h);}
 }
 void uniform3(const char* name,XrVector3f p){glUniform3f(glGetUniformLocation(program,name),p.x,p.y,p.z);}
 void uniformQ(const char* name,XrQuaternionf q){glUniform4f(glGetUniformLocation(program,name),q.x,q.y,q.z,q.w);}
 bool render(XrSession session,XrSpace space,XrTime time,const XrPosef& anchor,const XrPosef& screen,const ScreenSettings& s,const uint32_t* rgb,float dt){
  XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};XrViewLocateInfo locate{XR_TYPE_VIEW_LOCATE_INFO};locate.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;locate.displayTime=time;locate.space=space;XrViewState state{XR_TYPE_VIEW_STATE};uint32_t count;XR(xrLocateViews(session,&locate,&state,2,&count,views));
  if(count!=2||(state.viewStateFlags&(XR_VIEW_STATE_POSITION_VALID_BIT|XR_VIEW_STATE_ORIENTATION_VALID_BIT))!=(XR_VIEW_STATE_POSITION_VALID_BIT|XR_VIEW_STATE_ORIENTATION_VALID_BIT))return false;
  float mix3[3]={0,0,0};
  for(int i=0;i<kStrip;i++){float target[3];float peak=.001f;for(int c=0;c<3;c++){float v=float((rgb[i]>>(16-c*8))&255)/255.f;target[c]=v*v;peak=std::max(peak,target[c]);}
   // Lift midtones and saturation so the strip reads like LEDs; true black stays black.
   float gain=std::min(2.5f,1.f/std::sqrt(peak));float mean=(target[0]+target[1]+target[2])/3;
   for(int c=0;c<3;c++)target[c]=std::clamp((mean+(target[c]-mean)*1.6f)*gain,0.f,1.f);
   if(s.lightMode>.5f){for(int c=0;c<3;c++){float k=std::fmod(s.hue*6+float(5-c*2),6.f);float v=1-.7f*std::clamp(std::min(k,4-k),0.f,1.f);target[c]=v*v;}}
   for(int c=0;c<3;c++){color[i*3+c]+=(target[c]-color[i*3+c])*(1-std::exp(-dt*10));mix3[c]+=color[i*3+c]/kStrip;}
  }
  for(int c=0;c<3;c++)color[150+c]=mix3[c];
  glUseProgram(program);glBindVertexArray(vao);glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);
  uniform3("screenCenter",screen.position);uniformQ("screenRotation",screen.orientation);
  glUniform3fv(glGetUniformLocation(program,"strip"),51,color);glUniform4f(glGetUniformLocation(program,"settings"),s.environment,s.intensity,s.width,s.width*9/16);
  glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,nebula);glUniform1i(glGetUniformLocation(program,"sky"),0);
  glUniform1f(glGetUniformLocation(program,"curve"),s.curve);
  for(int i=0;i<2;i++){auto& e=eyes[i];auto& v=views[i];uint32_t index;XrSwapchainImageAcquireInfo ac{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};XR(xrAcquireSwapchainImage(e.swapchain,&ac,&index));XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wait.timeout=XR_INFINITE_DURATION;XR(xrWaitSwapchainImage(e.swapchain,&wait));
   glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,e.images[index].image,0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,e.depth);if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("Environment framebuffer incomplete");glViewport(0,0,e.w,e.h);
   glUseProgram(program);glBindVertexArray(vao);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glClear(GL_DEPTH_BUFFER_BIT);glUniform1i(glGetUniformLocation(program,"haloOnly"),0);
   uniform3("eye",v.pose.position);uniformQ("rotation",v.pose.orientation);glUniform4f(glGetUniformLocation(program,"fov"),std::tan(v.fov.angleLeft),std::tan(v.fov.angleRight),std::tan(v.fov.angleDown),std::tan(v.fov.angleUp));glDrawArrays(GL_TRIANGLES,0,3);
   if(s.environment<.5f){cinema.render(v,anchor,screen,s,color);glUseProgram(program);glBindVertexArray(vao);glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glUniform1i(glGetUniformLocation(program,"haloOnly"),1);glDrawArrays(GL_TRIANGLES,0,3);glDisable(GL_BLEND);}
   glBindFramebuffer(GL_FRAMEBUFFER,0);glFlush();XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};XR(xrReleaseSwapchainImage(e.swapchain,&release));
   projections[i].pose=v.pose;projections[i].fov=v.fov;projections[i].subImage.swapchain=e.swapchain;projections[i].subImage.imageRect.extent={e.w,e.h};
  }return true;
 }
 void destroy(){cinema.destroy();for(auto& e:eyes){if(e.swapchain){xrDestroySwapchain(e.swapchain);e.swapchain=XR_NULL_HANDLE;}if(e.depth)glDeleteRenderbuffers(1,&e.depth);}if(nebula)glDeleteTextures(1,&nebula);if(fbo)glDeleteFramebuffers(1,&fbo);if(vao)glDeleteVertexArrays(1,&vao);if(program)glDeleteProgram(program);}
};
