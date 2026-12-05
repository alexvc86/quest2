#pragma once
#include <android/asset_manager_jni.h>
#include <android/bitmap.h>
// Must match SCREEN_Y/SCREEN_Z in scripts/build-cinema.py (aperture 9.6 m wide at 7.5 m).
constexpr float kCinemaDistance=7.5f,kCinemaScreenZ=.35f;
constexpr int kStrip=50;
// Ambilight-style strip: top 0-15, bottom 16-31 (left to right), left 32-40, right 41-49 (top to bottom), 50 = mean.
static const char* kStripGlsl=R"(
  uniform vec3 strip[51];
  vec3 edgeCol(int base,int n,float t){float f=clamp(t,0.,1.)*float(n)-.5;int i0=int(clamp(floor(f),0.,float(n-1)));int i1=min(i0+1,n-1);return mix(strip[base+i0],strip[base+i1],clamp(f-float(i0),0.,1.));}
  vec3 rimColor(vec2 p,vec2 h){vec2 q=p/h;vec3 tb=edgeCol(q.y>0.?0:16,16,q.x*.5+.5);vec3 lr=edgeCol(q.x<0.?32:41,9,.5-q.y*.5);vec2 o=abs(p)-h;float k=h.y*.25;return mix(lr,tb,smoothstep(-k,k,o.y-o.x));}
)";
struct Cinema {
 GLuint program=0,vao=0,vbo=0;GLsizei count=0;
 void init(JNIEnv* env,jobject activity,GLuint(*compile)(GLenum,const char*)){
  jclass cls=env->GetObjectClass(activity);jobject assets=env->CallObjectMethod(activity,env->GetMethodID(cls,"getAssets","()Landroid/content/res/AssetManager;"));
  AAssetManager* manager=AAssetManager_fromJava(env,assets);AAsset* asset=AAssetManager_open(manager,"cinema-v1.mesh",AASSET_MODE_BUFFER);
  env->DeleteLocalRef(assets);env->DeleteLocalRef(cls);if(!asset)throw std::runtime_error("Missing cinema model");
  const auto* data=static_cast<const unsigned char*>(AAsset_getBuffer(asset));uint32_t n=0;if(AAsset_getLength(asset)>=8)std::memcpy(&n,data+4,4);
  if(!data||std::memcmp(data,"QDC1",4)||n==0||n>500000||n%3||AAsset_getLength(asset)!=8+int64_t(n)*11*4){AAsset_close(asset);throw std::runtime_error("Invalid cinema model");}
  count=n;glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,n*11*4,data+8,GL_STATIC_DRAW);AAsset_close(asset);
  for(int i=0;i<5;i++){int sizes[]={3,3,3,1,1};int offsets[]={0,3,6,9,10};glEnableVertexAttribArray(i);glVertexAttribPointer(i,sizes[i],GL_FLOAT,GL_FALSE,11*4,reinterpret_cast<void*>(offsets[i]*sizeof(float)));}
  const char* vs=R"(#version 300 es
  precision highp float;
  layout(location=0)in vec3 position;layout(location=1)in vec3 normal;layout(location=2)in vec3 color;layout(location=3)in float emission;layout(location=4)in float baked;
  uniform vec3 origin,eye;uniform vec4 roomRotation,rotation,fov;
  out vec3 worldPos,worldNormal,albedo;out float glow,ambient;
  vec3 rot(vec4 q,vec3 p){return p+2.*cross(q.xyz,cross(q.xyz,p)+q.w*p);}
  void main(){worldPos=origin+rot(roomRotation,position);worldNormal=rot(roomRotation,normal);albedo=color;glow=emission;ambient=baked;
   vec3 v=rot(vec4(-rotation.xyz,rotation.w),worldPos-eye);
   gl_Position=vec4((2.*v.x+(fov.y+fov.x)*v.z)/(fov.y-fov.x),(2.*v.y+(fov.w+fov.z)*v.z)/(fov.w-fov.z),-1.001*v.z-.10005,-v.z);
  })";
  std::string fs=std::string("#version 300 es\nprecision highp float;\n")+kStripGlsl+R"(
  in vec3 worldPos,worldNormal,albedo;in float glow,ambient;out vec4 frag;
  uniform vec3 screenCenter;uniform vec4 screenRotation;uniform float intensity,width;
  vec3 rot(vec4 q,vec3 p){return p+2.*cross(q.xyz,cross(q.xyz,p)+q.w*p);}
  void main(){
   vec3 local=rot(vec4(-screenRotation.xyz,screenRotation.w),worldPos-screenCenter);
   vec3 nearest=vec3(clamp(local.xy,vec2(-width*.5,-width*.28125),vec2(width*.5,width*.28125)),0.);
   vec3 delta=rot(screenRotation,nearest-local);float distance2=dot(delta,delta);
   float facing=.3+.7*abs(dot(normalize(worldNormal),normalize(delta+vec3(0.,.0001,0.))));
   vec2 h=vec2(width*.5,width*.28125);
   vec3 screenLight=mix(strip[50],rimColor(local.xy,h),smoothstep(0.,h.y*.35,length(max(abs(local.xy)-h,vec2(0.)))));
   vec3 col=albedo*ambient+albedo*glow+sqrt(albedo)*screenLight*intensity*facing*1.6/(1.+distance2*2.46/(width*width));
   frag=vec4(col,1.);
  })";
  GLuint v=compile(GL_VERTEX_SHADER,vs),f=compile(GL_FRAGMENT_SHADER,fs.c_str());program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);GLint ok;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Cinema shader link failed");LOG("Cinema model ready: %d triangles",count/3);
 }
 void q(const char* name,XrQuaternionf value){glUniform4f(glGetUniformLocation(program,name),value.x,value.y,value.z,value.w);}
 void v(const char* name,XrVector3f value){glUniform3f(glGetUniformLocation(program,name),value.x,value.y,value.z);}
 void render(const XrView& view,const XrPosef& anchor,const XrPosef& screen,const ScreenSettings& settings,const float* colors){
  glUseProgram(program);glBindVertexArray(vao);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
  v("origin",anchor.position);v("eye",view.pose.position);q("rotation",view.pose.orientation);
  const auto a=anchor.orientation;float yaw=std::atan2(2*(a.x*a.z+a.w*a.y),1-2*(a.x*a.x+a.y*a.y));q("roomRotation",{0,std::sin(yaw/2),0,std::cos(yaw/2)});
  v("screenCenter",screen.position);q("screenRotation",screen.orientation);
  glUniform4f(glGetUniformLocation(program,"fov"),std::tan(view.fov.angleLeft),std::tan(view.fov.angleRight),std::tan(view.fov.angleDown),std::tan(view.fov.angleUp));
  glUniform3fv(glGetUniformLocation(program,"strip"),51,colors);glUniform1f(glGetUniformLocation(program,"intensity"),settings.intensity);glUniform1f(glGetUniformLocation(program,"width"),settings.width);glDrawArrays(GL_TRIANGLES,0,count);
 }
 void destroy(){if(vbo)glDeleteBuffers(1,&vbo);if(vao)glDeleteVertexArrays(1,&vao);if(program)glDeleteProgram(program);}
};
