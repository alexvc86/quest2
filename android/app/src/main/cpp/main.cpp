#include <jni.h>
#include "menu.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <atomic>
#include <vector>
#include <string>
#include <stdexcept>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <thread>
#include <chrono>

#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"QuestDirectXR",__VA_ARGS__)
static std::atomic<bool> quit{false}, videoReady{false};
static void check(XrResult result,const char* op) {
 if(XR_FAILED(result)) throw std::runtime_error(std::string(op)+" failed: "+std::to_string(result));
}
#define XR(call) check((call),#call)
#include "environment.h"
static std::atomic<uint32_t> ambientColors[kStrip];
struct App {
 JNIEnv* env; jobject activity; jclass cls;
 EGLDisplay display=EGL_NO_DISPLAY; EGLContext context=EGL_NO_CONTEXT; EGLSurface eglSurface=EGL_NO_SURFACE; EGLConfig config{};
 XrInstance instance=XR_NULL_HANDLE; XrSession session=XR_NULL_HANDLE; XrSystemId system=XR_NULL_SYSTEM_ID;
 XrSpace local=XR_NULL_HANDLE,view=XR_NULL_HANDLE;
 XrSwapchain video=XR_NULL_HANDLE,status=XR_NULL_HANDLE,menuSwapchain=XR_NULL_HANDLE;
 XrActionSet actions=XR_NULL_HANDLE; XrAction centerAction=XR_NULL_HANDLE,sizeAction=XR_NULL_HANDLE,distanceAction=XR_NULL_HANDLE;
 jobject videoSurface=nullptr,statusSurface=nullptr,menuSurface=nullptr;
 SettingsMenu menu;
 Environment environment;
 bool cylinderAvailable=false;
 jmethodID pollMethod=nullptr;
 bool running=false,streaming=false,recenter=true;
 XrSessionState state=XR_SESSION_STATE_UNKNOWN;
 XrPosef screen{{0,0,0,1},{0,0,-2.5f}};
 XrPosef anchor{{0,0,0,1},{0,0,0}};
 float width=3.2f,distance=2.5f;
 App(JNIEnv* e,jobject a):env(e),activity(a),cls(e->GetObjectClass(a)){}
 void javaError() { if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();throw std::runtime_error("Java streaming callback failed");} }
 void stopStreams(){ if(streaming){env->CallVoidMethod(activity,env->GetMethodID(cls,"stopStreams","()V"));streaming=false;videoReady=false;if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();}} }
 ~App(){
  stopStreams();
  environment.destroy();
  if(video)xrDestroySwapchain(video);if(status)xrDestroySwapchain(status);if(menuSwapchain)xrDestroySwapchain(menuSwapchain);
  if(local)xrDestroySpace(local);if(view)xrDestroySpace(view);
  if(session)xrDestroySession(session);if(actions)xrDestroyActionSet(actions);if(instance)xrDestroyInstance(instance);
  if(display!=EGL_NO_DISPLAY){eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);if(eglSurface!=EGL_NO_SURFACE)eglDestroySurface(display,eglSurface);if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);eglTerminate(display);}
 }
 XrPath path(const char* name){XrPath p;XR(xrStringToPath(instance,name,&p));return p;}
 void init(){
  JavaVM* vm=nullptr;env->GetJavaVM(&vm);
  PFN_xrInitializeLoaderKHR loader=nullptr;
  XR(xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",reinterpret_cast<PFN_xrVoidFunction*>(&loader)));
  XrLoaderInitInfoAndroidKHR init{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};init.applicationVM=vm;init.applicationContext=activity;
  XR(loader(reinterpret_cast<XrLoaderInitInfoBaseHeaderKHR*>(&init)));
  uint32_t count=0;XR(xrEnumerateInstanceExtensionProperties(nullptr,0,&count,nullptr));
  std::vector<XrExtensionProperties> available(count,{XR_TYPE_EXTENSION_PROPERTIES});
  XR(xrEnumerateInstanceExtensionProperties(nullptr,count,&count,available.data()));
  std::vector<const char*> extensions={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME,XR_KHR_ANDROID_SURFACE_SWAPCHAIN_EXTENSION_NAME,XR_FB_COMPOSITION_LAYER_IMAGE_LAYOUT_EXTENSION_NAME};
  for(const char* required:extensions){bool found=false;for(auto& x:available)if(!strcmp(required,x.extensionName))found=true;if(!found)throw std::runtime_error(std::string("Missing OpenXR extension: ")+required);LOG("Extension %s",required);}
  for(auto& x:available)if(!strcmp(x.extensionName,XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME))cylinderAvailable=true;
  LOG("Cylinder extension available=%d",cylinderAvailable);
  if(cylinderAvailable)extensions.push_back(XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME);
  XrInstanceCreateInfoAndroidKHR android{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};android.applicationVM=vm;android.applicationActivity=activity;
  XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};ci.next=&android;strcpy(ci.applicationInfo.applicationName,"QuestDirect");ci.applicationInfo.applicationVersion=1;ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,34);ci.enabledExtensionCount=extensions.size();ci.enabledExtensionNames=extensions.data();
  XR(xrCreateInstance(&ci,&instance));
  XrSystemGetInfo sg{XR_TYPE_SYSTEM_GET_INFO};sg.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;XR(xrGetSystem(instance,&sg,&system));
  PFN_xrGetOpenGLESGraphicsRequirementsKHR requirements=nullptr;XR(xrGetInstanceProcAddr(instance,"xrGetOpenGLESGraphicsRequirementsKHR",reinterpret_cast<PFN_xrVoidFunction*>(&requirements)));
  XrGraphicsRequirementsOpenGLESKHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};XR(requirements(instance,system,&req));
  display=eglGetDisplay(EGL_DEFAULT_DISPLAY);if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr))throw std::runtime_error("EGL initialization failed");
  eglBindAPI(EGL_OPENGL_ES_API);
  EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};EGLint configs=0;
  if(!eglChooseConfig(display,attrs,&config,1,&configs)||configs==0)throw std::runtime_error("No EGL config");
  EGLint ctxAttrs[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctxAttrs);
  EGLint pb[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};eglSurface=eglCreatePbufferSurface(display,config,pb);
  if(context==EGL_NO_CONTEXT||eglSurface==EGL_NO_SURFACE||!eglMakeCurrent(display,eglSurface,eglSurface,context))throw std::runtime_error("EGL context failed");
  XrGraphicsBindingOpenGLESAndroidKHR binding{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};binding.display=display;binding.config=config;binding.context=context;
  XrSessionCreateInfo sc{XR_TYPE_SESSION_CREATE_INFO};sc.next=&binding;sc.systemId=system;XR(xrCreateSession(instance,&sc,&session));
  XrReferenceSpaceCreateInfo space{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};space.poseInReferenceSpace.orientation.w=1;space.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;XR(xrCreateReferenceSpace(session,&space,&local));space.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_VIEW;XR(xrCreateReferenceSpace(session,&space,&view));
  PFN_xrCreateSwapchainAndroidSurfaceKHR create=nullptr;XR(xrGetInstanceProcAddr(instance,"xrCreateSwapchainAndroidSurfaceKHR",reinterpret_cast<PFN_xrVoidFunction*>(&create)));
  XrSwapchainCreateInfo sw{XR_TYPE_SWAPCHAIN_CREATE_INFO};sw.usageFlags=XR_SWAPCHAIN_USAGE_SAMPLED_BIT;sw.width=1920;sw.height=1080;
  XR(create(session,&sw,&video,&videoSurface));sw.width=1024;sw.height=320;XR(create(session,&sw,&status,&statusSurface));sw.width=1024;sw.height=640;XR(create(session,&sw,&menuSwapchain,&menuSurface));
  pollMethod=env->GetMethodID(cls,"pollControl","(Z)J");
  auto values=(jfloatArray)env->CallObjectMethod(activity,env->GetMethodID(cls,"loadSettings","()[F"));javaError();
  if(values&&env->GetArrayLength(values)==9){float v[9];env->GetFloatArrayRegion(values,0,9,v);bool finite=true;for(float x:v)finite=finite&&std::isfinite(x);if(finite)menu.settings={v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8]};}if(values)env->DeleteLocalRef(values);
  menu.settings.clamp();width=menu.settings.width;distance=menu.settings.distance;
  environment.init(instance,system,session,local,env,activity);
  XrActionSetCreateInfo asc{XR_TYPE_ACTION_SET_CREATE_INFO};strcpy(asc.actionSetName,"screen");strcpy(asc.localizedActionSetName,"Screen controls");XR(xrCreateActionSet(instance,&asc,&actions));
  auto action=[&](const char* name,const char* title,XrActionType type,XrAction* out){XrActionCreateInfo ac{XR_TYPE_ACTION_CREATE_INFO};ac.actionType=type;strcpy(ac.actionName,name);strcpy(ac.localizedActionName,title);XR(xrCreateAction(actions,&ac,out));};
  action("recenter","Recenter screen",XR_ACTION_TYPE_BOOLEAN_INPUT,&centerAction);
  action("size","Screen size",XR_ACTION_TYPE_VECTOR2F_INPUT,&sizeAction);
  action("distance","Screen distance",XR_ACTION_TYPE_VECTOR2F_INPUT,&distanceAction);
  XrActionSuggestedBinding bindings[]={{centerAction,path("/user/hand/right/input/a/click")},{sizeAction,path("/user/hand/right/input/thumbstick")},{distanceAction,path("/user/hand/left/input/thumbstick")}};
  XrInteractionProfileSuggestedBinding suggest{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};suggest.interactionProfile=path("/interaction_profiles/oculus/touch_controller");suggest.countSuggestedBindings=3;suggest.suggestedBindings=bindings;XR(xrSuggestInteractionProfileBindings(instance,&suggest));
  XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};attach.countActionSets=1;attach.actionSets=&actions;XR(xrAttachSessionActionSets(session,&attach));
  LOG("OpenXR ready: direct Android Surface, 1920x1080");
 }
 bool cinemaMode()const{return menu.settings.environment<.5f;}
 // Cinema: the panel sits exactly on the room's screen; width/distance keep their angular meaning.
 float effDistance()const{return cinemaMode()?kCinemaDistance:distance;}
 float effWidth()const{return cinemaMode()?width*kCinemaDistance/distance:width;}
 void position(){
  const float distance=effDistance(),lift=cinemaMode()?kCinemaScreenZ:0.f;
  const auto q=anchor.orientation;
  // Rotate (0,0,-distance) into the local reference space.
  screen.orientation=q;
  screen.position={anchor.position.x-distance*2*(q.x*q.z+q.w*q.y),anchor.position.y+menu.settings.height+lift-distance*2*(q.y*q.z-q.w*q.x),anchor.position.z-distance*(1-2*(q.x*q.x+q.y*q.y))};
 }
 void inputs(XrTime time,float dt){
  const bool focused=state==XR_SESSION_STATE_FOCUSED;
  uint64_t control=(uint64_t)env->CallLongMethod(activity,pollMethod,focused);javaError();
  double now=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  bool wasOpen=menu.open;menu.input((control>>32)!=0,(uint32_t)control,now);
  if(wasOpen!=menu.open)LOG("DualSense menu %s",menu.open?"opened":"closed");
  if(!cylinderAvailable)menu.settings.curve=0;
  if(menu.closeRequested){env->CallVoidMethod(activity,env->GetMethodID(cls,"closeMenu","()V"));javaError();menu.closeRequested=false;}
  if(menu.recenter){recenter=true;menu.recenter=false;}
  width=menu.settings.width;distance=menu.settings.distance;
  if(menu.open&&menu.dirty){env->CallVoidMethod(activity,env->GetMethodID(cls,"drawMenu","(Landroid/view/Surface;IFFFFFFFFF)V"),menuSurface,menu.selected,menu.settings.width,menu.settings.distance,menu.settings.height,menu.settings.curve,menu.settings.volume,menu.settings.environment,menu.settings.intensity,menu.settings.lightMode,menu.settings.hue);javaError();menu.dirty=false;}

  if(state==XR_SESSION_STATE_FOCUSED){
   XrActiveActionSet active{actions,XR_NULL_PATH};XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};sync.countActiveActionSets=1;sync.activeActionSets=&active;XR(xrSyncActions(session,&sync));
   XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=centerAction;XrActionStateBoolean b{XR_TYPE_ACTION_STATE_BOOLEAN};XR(xrGetActionStateBoolean(session,&get,&b));if(b.isActive&&b.changedSinceLastSync&&b.currentState)recenter=true;
   XrActionStateVector2f vec{XR_TYPE_ACTION_STATE_VECTOR2F};get.action=sizeAction;XR(xrGetActionStateVector2f(session,&get,&vec));if(vec.isActive&&fabs(vec.currentState.y)>.2f)width=std::clamp(width+vec.currentState.y*dt*1.5f,1.0f,7.0f);
   get.action=distanceAction;XR(xrGetActionStateVector2f(session,&get,&vec));if(vec.isActive&&fabs(vec.currentState.y)>.2f)distance=std::clamp(distance-vec.currentState.y*dt,1.0f,6.0f);
  }
  menu.settings.width=width;menu.settings.distance=distance;
  if(recenter){XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};XR(xrLocateSpace(view,local,time,&loc));if((loc.locationFlags&(XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT))==(XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)){anchor=loc.pose;
   // Preserve gaze yaw/pitch, but discard head roll so the screen stays level.
   const auto q=anchor.orientation;
   const float yaw=std::atan2(2*(q.x*q.z+q.w*q.y),1-2*(q.x*q.x+q.y*q.y));
   const float pitch=std::asin(std::clamp(2*(q.w*q.x-q.y*q.z),-1.0f,1.0f));
   const float sy=std::sin(yaw/2),cy=std::cos(yaw/2),sp=std::sin(pitch/2),cp=std::cos(pitch/2);
   anchor.orientation={cy*sp,sy*cp,-sy*sp,cy*cp};
   recenter=false;LOG("Screen recentered with roll removed");}}
  position();
 }
 void run(){
  bool end=false,exitRequested=false;
  while(!end){
   XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
   while(xrPollEvent(instance,&event)==XR_SUCCESS){
    if(event.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){auto* change=reinterpret_cast<XrEventDataSessionStateChanged*>(&event);state=change->state;LOG("Session state %d",state);
     if(state==XR_SESSION_STATE_READY){XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};begin.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;XR(xrBeginSession(session,&begin));running=true;recenter=true;}
     bool visible=state==XR_SESSION_STATE_VISIBLE||state==XR_SESSION_STATE_FOCUSED;
     if(!visible)stopStreams();
     if(state==XR_SESSION_STATE_STOPPING){XR(xrEndSession(session));running=false;}
     if(state==XR_SESSION_STATE_EXITING||state==XR_SESSION_STATE_LOSS_PENDING)end=true;
    }else if(event.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING)end=true;
    else if(event.type==XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING)recenter=true;
    event={XR_TYPE_EVENT_DATA_BUFFER};
   }
   if(end)break;
   if(quit){stopStreams();if(!running)break;if(!exitRequested){XR(xrRequestExitSession(session));exitRequested=true;}}
   if(!running){std::this_thread::sleep_for(std::chrono::milliseconds(15));continue;}
   XrFrameWaitInfo wait{XR_TYPE_FRAME_WAIT_INFO};XrFrameState frame{XR_TYPE_FRAME_STATE};XR(xrWaitFrame(session,&wait,&frame));
   XrFrameBeginInfo begin{XR_TYPE_FRAME_BEGIN_INFO};XR(xrBeginFrame(session,&begin));
   bool visible=state==XR_SESSION_STATE_VISIBLE||state==XR_SESSION_STATE_FOCUSED;
   if(visible&&!streaming&&!quit){videoReady=false;env->CallVoidMethod(activity,env->GetMethodID(cls,"startStreams","(Landroid/view/Surface;Landroid/view/Surface;)V"),videoSurface,statusSurface);javaError();streaming=true;}
   inputs(frame.predictedDisplayTime,std::min(.05f,float(frame.predictedDisplayPeriod)*1e-9f));
   XrCompositionLayerQuad layer{XR_TYPE_COMPOSITION_LAYER_QUAD};layer.space=local;layer.eyeVisibility=XR_EYE_VISIBILITY_BOTH;layer.pose=screen;
   bool ready=videoReady.load();layer.subImage.swapchain=ready?video:status;layer.subImage.imageRect.extent=ready?XrExtent2Di{1920,1080}:XrExtent2Di{1024,320};const float w=effWidth();layer.size={w,ready?w*9/16:w*320/1024};
   // Android decoder surfaces use a top-left origin; the GL composition path
   // needs the image-layout flip. The runtime applies it without a copy.
   XrCompositionLayerImageLayoutFB layout{XR_TYPE_COMPOSITION_LAYER_IMAGE_LAYOUT_FB};
   layout.flags=XR_COMPOSITION_LAYER_IMAGE_LAYOUT_VERTICAL_FLIP_BIT_FB;
   layer.next=&layout; // Both decoder and Canvas status surfaces use Android orientation.
   XrCompositionLayerCylinderKHR cylinder{XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR};
   const XrCompositionLayerBaseHeader* layers[3]={reinterpret_cast<XrCompositionLayerBaseHeader*>(&environment.layer),reinterpret_cast<XrCompositionLayerBaseHeader*>(&layer),nullptr};
   if(ready&&cylinderAvailable&&menu.settings.curve>.001f){
    cylinder.next=&layout;cylinder.space=local;cylinder.eyeVisibility=XR_EYE_VISIBILITY_BOTH;cylinder.subImage=layer.subImage;
    cylinder.centralAngle=menu.settings.curve*1.6f;cylinder.radius=w/cylinder.centralAngle;cylinder.aspectRatio=16.f/9.f;cylinder.pose=screen;
    auto q=screen.orientation;float r=cylinder.radius;
    cylinder.pose.position.x+=r*2*(q.x*q.z+q.w*q.y);cylinder.pose.position.y+=r*2*(q.y*q.z-q.w*q.x);cylinder.pose.position.z+=r*(1-2*(q.x*q.x+q.y*q.y));
    layers[1]=reinterpret_cast<XrCompositionLayerBaseHeader*>(&cylinder);
   }
   XrCompositionLayerQuad menuLayer{XR_TYPE_COMPOSITION_LAYER_QUAD};
   // Canvas-backed Android surfaces need the same vertical correction as video.
   menuLayer.next=&layout;
   menuLayer.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
   menuLayer.space=view;menuLayer.eyeVisibility=XR_EYE_VISIBILITY_BOTH;menuLayer.pose={{0,0,0,1},{0,0,-1.5f}};
   menuLayer.subImage.swapchain=menuSwapchain;menuLayer.subImage.imageRect.extent={1024,640};menuLayer.size={1.4f,.875f};
   layers[2]=reinterpret_cast<XrCompositionLayerBaseHeader*>(&menuLayer);
   XrFrameEndInfo finish{XR_TYPE_FRAME_END_INFO};finish.displayTime=frame.predictedDisplayTime;finish.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
   if(frame.shouldRender&&visible&&streaming){uint32_t colors[kStrip];for(int i=0;i<kStrip;i++)colors[i]=videoReady.load()?ambientColors[i].load():0x2858a8;ScreenSettings shown=menu.settings;shown.width=w;bool background=environment.render(session,local,frame.predictedDisplayTime,anchor,screen,shown,colors,std::min(.05f,float(frame.predictedDisplayPeriod)*1e-9f));finish.layerCount=(menu.open?2:1)+(background?1:0);finish.layers=background?layers:layers+1;}
   XR(xrEndFrame(session,&finish));
  }
 }
};
extern "C" JNIEXPORT void JNICALL Java_com_questdirect_app_MainActivity_nativeRun(JNIEnv* env,jobject activity){
 quit=false;videoReady=false;
 try {App app(env,activity);app.init();app.run();}
 catch(const std::exception& e){__android_log_print(ANDROID_LOG_ERROR,"QuestDirectXR","%s",e.what());jclass cls=env->GetObjectClass(activity);jstring msg=env->NewStringUTF(e.what());env->CallVoidMethod(activity,env->GetMethodID(cls,"showFatal","(Ljava/lang/String;)V"),msg);env->DeleteLocalRef(msg);}
}
extern "C" JNIEXPORT void JNICALL Java_com_questdirect_app_MainActivity_nativeStop(JNIEnv*,jobject){quit=true;}
extern "C" JNIEXPORT void JNICALL Java_com_questdirect_app_MainActivity_nativeVideoReady(JNIEnv*,jobject,jboolean ready){videoReady=ready;}
extern "C" JNIEXPORT void JNICALL Java_com_questdirect_app_MainActivity_nativeAmbientStrip(JNIEnv* env,jobject,jintArray colors){jint v[kStrip];if(!colors||env->GetArrayLength(colors)<kStrip)return;env->GetIntArrayRegion(colors,0,kStrip,v);for(int i=0;i<kStrip;i++)ambientColors[i]=uint32_t(v[i]);}
