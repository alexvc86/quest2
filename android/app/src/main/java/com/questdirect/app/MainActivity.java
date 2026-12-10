package com.questdirect.app;

import android.app.Activity;
import android.os.Bundle;
import android.os.Process;
import android.os.SystemClock;
import android.view.Surface;
import android.view.SurfaceView;
import android.view.WindowManager;
import android.widget.TextView;
import android.widget.Toast;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.media.*;
import android.util.Log;
import org.json.JSONObject;
import java.io.*;
import java.net.*;
import java.nio.*;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;

public final class MainActivity extends Activity {
 static { System.loadLibrary("questdirect"); }
 private static final String TAG="QuestDirect";
 private native void nativeRun();
 private native void nativeStop();
 private native void nativeVideoReady(boolean ready);
 private native void nativeAmbientStrip(int[] colors);
 public android.graphics.Bitmap loadNebula(){return MenuPainter.loadNebula(this);}
 private final android.os.HandlerThread ambientThread=new android.os.HandlerThread("QuestDirect-Ambient");
 private android.os.Handler ambientHandler;
 private volatile boolean dynamicLight=true;
 private Thread xrThread;
 private volatile float volume=.7f;
 private volatile long controlTick=0,controlReceived=0,controlValue=0;
 private volatile int closeEpoch=0;
 private volatile boolean controlAlive=true;
 private DatagramSocket controlSocket;
 private Thread controlThread;
 public float[] loadSettings(){
  android.content.SharedPreferences p=getSharedPreferences("screen",0);
  float[] values={p.getFloat("width",3.2f),p.getFloat("distance",2.5f),p.getFloat("height",0),p.getFloat("curve",0),p.getFloat("volume",.7f),p.getFloat("environment",0),p.getFloat("intensity",.45f),p.getFloat("lightMode",0),p.getFloat("hue",.60f)};
  float[] defaults={3.2f,2.5f,0,0,.7f,0,.45f,0,.60f};for(int i=0;i<values.length;i++)if(!Float.isFinite(values[i]))values[i]=defaults[i];
  dynamicLight=values[6]>0&&values[7]<.5f;
  volume=Float.isFinite(values[4])?Math.max(0,Math.min(1,values[4])):.7f;return values;
 }
 public long pollControl(boolean focused){
  controlTick=focused?SystemClock.elapsedRealtime():0;
  return focused&&controlReceived>0&&SystemClock.elapsedRealtime()-controlReceived<250?controlValue:0;
 }
 public void closeMenu(){closeEpoch++;}
 public void drawMenu(Surface surface,int selected,float width,float distance,float height,float curve,float gain,float environment,float intensity,float mode,float hue){
  volume=gain;
  dynamicLight=intensity>0&&mode<.5f;
  getSharedPreferences("screen",0).edit().putFloat("width",width).putFloat("distance",distance).putFloat("height",height).putFloat("curve",curve).putFloat("volume",gain).putFloat("environment",environment).putFloat("intensity",intensity).putFloat("lightMode",mode).putFloat("hue",hue).apply();
  Canvas c=null;
  try{
   c=surface.lockCanvas(null);MenuPainter.draw(c,selected,width,distance,height,curve,gain,environment,intensity,mode,hue);
  }catch(Exception e){Log.e(TAG,"Menu surface",e);}finally{if(c!=null)surface.unlockCanvasAndPost(c);}
 }
 private void controlLoop(){
  int session=(int)(System.nanoTime()&0x7fffffff);if(session==0)session=1;int seq=0;int lastAttached=-1;
  while(controlAlive){
   try(DatagramSocket socket=new DatagramSocket()){
    final String host=hostOf();controlSocket=socket;socket.connect(InetAddress.getByName(host),7531);socket.setSoTimeout(150);
    byte[] buffer=new byte[128];
    while(controlAlive&&host.equals(hostOf())){
     long tick=controlTick;
     if(tick==0||SystemClock.elapsedRealtime()-tick>250){controlValue=0;controlReceived=0;SystemClock.sleep(30);continue;}
     seq++;if(seq<=0)seq=1;
     String request="QD1 "+session+" "+seq+" "+closeEpoch;
     byte[] bytes=request.getBytes(java.nio.charset.StandardCharsets.US_ASCII);socket.send(new DatagramPacket(bytes,bytes.length));
     long deadline=SystemClock.elapsedRealtime()+150;
     while(controlAlive&&SystemClock.elapsedRealtime()<deadline){
      DatagramPacket response=new DatagramPacket(buffer,buffer.length);socket.receive(response);
      String[] parts=new String(response.getData(),0,response.getLength(),java.nio.charset.StandardCharsets.US_ASCII).trim().split(" +");
      if(parts.length!=6||!parts[0].equals("QD1")||Long.parseLong(parts[1])!=session||Long.parseLong(parts[2])!=seq)continue;
      int attached=Integer.parseInt(parts[5]);if(attached!=lastAttached){Log.i(TAG,"Control attached="+attached);lastAttached=attached;}
      boolean active=parts[3].equals("1");long buttons=Long.parseLong(parts[4]);
      controlValue=active?(1L<<32)|(buttons&0xffffffffL):0;controlReceived=SystemClock.elapsedRealtime();break;
     }
     SystemClock.sleep(16);
    }
   }catch(Exception e){controlValue=0;controlReceived=0;if(controlAlive)SystemClock.sleep(200);}
   finally{controlSocket=null;}
  }
 }

 private volatile Streams streams;
 private volatile String baseUrl="http://192.168.1.137:7520";
 private String hostOf(){try{return new URL(baseUrl).getHost();}catch(MalformedURLException e){return "";}}
 private synchronized void recordFailure(String channel,Exception error){
  // Bounded private history survives logcat rotation and app restarts.
  File current=new File(getFilesDir(),"stream-errors.log"),previous=new File(getFilesDir(),"stream-errors.previous.log");
  try{
   if(current.length()>131072){if(previous.exists()&&!previous.delete())return;if(!current.renameTo(previous))return;}
   try(PrintWriter out=new PrintWriter(new OutputStreamWriter(new FileOutputStream(current,true),java.nio.charset.StandardCharsets.UTF_8))){
    out.println("time="+System.currentTimeMillis()+" uptime="+SystemClock.elapsedRealtime()+" app=0.4.2 channel="+channel+" server="+baseUrl);
    error.printStackTrace(out);
   }
  }catch(IOException e){Log.w(TAG,"Cannot save stream diagnostics",e);}
 }
 @Override public void onCreate(Bundle state){
  super.onCreate(state);
  getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
  setVolumeControlStream(AudioManager.STREAM_MUSIC);
  String address=getIntent().getStringExtra("server");
  String saved=getSharedPreferences("screen",0).getString("host","");
  if(address!=null&&address.matches("[0-9.]+:[0-9]{1,5}"))baseUrl="http://"+address;
  else if(saved.matches("[0-9.]+"))baseUrl="http://"+saved+":7520"; // last PS5 found; rediscovered if it stops answering
  setContentView(new SurfaceView(this));
  ambientThread.start();ambientHandler=new android.os.Handler(ambientThread.getLooper());
  controlThread=new Thread(this::controlLoop,"QuestDirect-Control");controlThread.start();
  xrThread=new Thread(this::nativeRun,"QuestDirect-XR");xrThread.start();
 }
 @Override protected void onDestroy(){controlAlive=false;controlTick=0;DatagramSocket s=controlSocket;if(s!=null)s.close();nativeStop();ambientThread.quitSafely();super.onDestroy();}
 public void showFatal(String message){
  Log.e(TAG,message);
  runOnUiThread(()->{TextView text=new TextView(this);text.setTextColor(Color.WHITE);text.setBackgroundColor(Color.BLACK);text.setTextSize(24);text.setPadding(40,40,40,40);text.setText("QuestDirect\n\n"+message);setContentView(text);Toast.makeText(this,message,Toast.LENGTH_LONG).show();});
 }
 // Called only on the OpenXR thread while the session is visible.
 public void startStreams(Surface video,Surface status){
  stopStreams();Streams next=new Streams(video,status);streams=next;next.start();
 }
 public void stopStreams(){Streams old=streams;streams=null;if(old!=null)old.stop();nativeVideoReady(false);}
 static void join(Thread thread){if(thread==null||thread==Thread.currentThread())return;try{thread.join(10000);}catch(InterruptedException e){Thread.currentThread().interrupt();}}
 final class Streams {
  final Surface video,status;
  final Set<HttpURLConnection> connections=ConcurrentHashMap.newKeySet();
  volatile boolean alive=true;
  Thread videoThread,audioThread;
  volatile long decoded=0,audioPackets=0,lastRendered=0;
  long sampledFrame=-1;
  // 64x36 copy, at most ~6 requests/second, never on XR/decode threads. Edge bands become 50 LED segments:
  // top 16, bottom 16 (left to right), left 9, right 9 (top to bottom).
  static final int SW=64,SH=36;
  final android.graphics.Bitmap colorSample=android.graphics.Bitmap.createBitmap(SW,SH,android.graphics.Bitmap.Config.ARGB_8888);
  final int[] colorPixels=new int[SW*SH];
  final int[] strip=new int[50];
  int sampleFailures=0;long sampleCount=0,sampleElapsed=0;
  void sampleColor(){
   if(!alive||streams!=this)return;
   if(!dynamicLight||decoded==sampledFrame||lastRendered==0||SystemClock.elapsedRealtime()-lastRendered>500){ambientHandler.postDelayed(this::sampleColor,250);return;}
   sampledFrame=decoded;
   long started=SystemClock.elapsedRealtime();
   try{android.view.PixelCopy.request(video,colorSample,result->{
    if(!alive||streams!=this)return;
    if(result==android.view.PixelCopy.SUCCESS){
     colorSample.getPixels(colorPixels,0,SW,0,0,SW,SH);
     for(int i=0;i<16;i++){strip[i]=averageRegion(i*4,0,i*4+4,6);strip[16+i]=averageRegion(i*4,30,i*4+4,36);}
     for(int j=0;j<9;j++){strip[32+j]=averageRegion(0,j*4,8,j*4+4);strip[41+j]=averageRegion(56,j*4,64,j*4+4);}
     nativeAmbientStrip(strip);sampleFailures=0;
     sampleElapsed+=SystemClock.elapsedRealtime()-started;sampleCount++;if(sampleCount%240==0)Log.i(TAG,"Ambient samples="+sampleCount+" mean copy ms="+(sampleElapsed/(double)sampleCount)+" top0="+Integer.toHexString(strip[0])+" left0="+Integer.toHexString(strip[32])+" right0="+Integer.toHexString(strip[41]));
    }else{if(sampleFailures++%20==0)Log.w(TAG,"Ambient PixelCopy result="+result);java.util.Arrays.fill(strip,0x2858a8);nativeAmbientStrip(strip);}
    ambientHandler.postDelayed(this::sampleColor,sampleFailures>4?1000:160);
   },ambientHandler);}catch(IllegalArgumentException e){if(sampleFailures++%20==0)Log.w(TAG,"Ambient surface unavailable",e);ambientHandler.postDelayed(this::sampleColor,1000);}
  }
  int averageRegion(int x0,int y0,int x1,int y1){
   long r=0,g=0,b=0;int count=0;
   for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){int pixel=colorPixels[y*SW+x];int red=Color.red(pixel),green=Color.green(pixel),blue=Color.blue(pixel);r+=red*red;g+=green*green;b+=blue*blue;count++;}
   return Color.rgb((int)Math.sqrt(r/(double)count),(int)Math.sqrt(g/(double)count),(int)Math.sqrt(b/(double)count));
  }
  Streams(Surface v,Surface s){video=v;status=s;}
  void start(){draw("Conectando con PS5",baseUrl,"L1 + R1 + Options: mantener para abrir ajustes");videoThread=new Thread(this::videoLoop,"QuestDirect-Video");audioThread=new Thread(this::audioLoop,"QuestDirect-Audio");videoThread.start();audioThread.start();ambientHandler.postDelayed(this::sampleColor,1000);}
  void stop(){alive=false;for(HttpURLConnection c:connections)c.disconnect();join(videoThread);join(audioThread);Log.i(TAG,"Streams stopped: video="+decoded+" audio="+audioPackets);}
  synchronized void draw(String title,String detail,String help){
   if(!alive)return;Canvas canvas=null;
   try{canvas=status.lockCanvas(null);canvas.drawColor(Color.rgb(13,20,32));Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);p.setColor(Color.rgb(89,210,220));p.setTextSize(36);canvas.drawText("QUESTDIRECT",42,60,p);p.setColor(Color.WHITE);p.setTextSize(34);canvas.drawText(title,42,128,p);p.setTextSize(24);canvas.drawText(detail.length()>72?detail.substring(0,72):detail,42,190,p);p.setColor(Color.LTGRAY);canvas.drawText(help,42,260,p);}catch(Exception e){Log.w(TAG,"Status surface",e);}finally{if(canvas!=null)status.unlockCanvasAndPost(canvas);}
  }
  HttpURLConnection connect(String path)throws IOException{
   if(!alive)throw new IOException("Stopped");
   HttpURLConnection c=(HttpURLConnection)new URL(baseUrl+path).openConnection();
   c.setConnectTimeout(4000);c.setReadTimeout(4000);c.setUseCaches(false);c.setRequestProperty("Connection","close");connections.add(c);
   try{if(!alive)throw new IOException("Stopped");if(c.getResponseCode()!=200)throw new IOException("HTTP "+c.getResponseCode());offline.set(0);return c;}
   catch(IOException e){close(c);throw e;}
  }
  void close(HttpURLConnection c){if(c!=null){connections.remove(c);c.disconnect();}}
  JSONObject config()throws Exception{
   HttpURLConnection c=connect("/config.json");
   try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){
    byte[] buffer=new byte[2048];int n;while((n=in.read(buffer))!=-1){if(out.size()+n>65536)throw new IOException("Config too large");out.write(buffer,0,n);}return new JSONObject(out.toString("UTF-8"));
   }finally{close(c);}
  }
  final AtomicBoolean scanning=new AtomicBoolean();volatile long lastScan=0;final java.util.concurrent.atomic.AtomicInteger offline=new java.util.concurrent.atomic.AtomicInteger();
  boolean unreachable(Exception e){return e instanceof ConnectException||e instanceof SocketTimeoutException||e instanceof NoRouteToHostException||e instanceof UnknownHostException;}
  String friendly(Exception e){if(e instanceof EOFException)return "La PS5 cerro el flujo; reconectando automaticamente";return unreachable(e)?"Sin respuesta de la PS5 ("+hostOf()+"). ¿Está encendida y con QuestDirect cargado? Comprueba tambien si la VPN bloquea la red local.":(e.getMessage()==null?e.toString():e.getMessage());}
  // The payload is not modified: look for the host answering /config.json on port 7520 in the Quest's /24.
  String scanNetwork(){
   String own=null;
   try{for(NetworkInterface ni:java.util.Collections.list(NetworkInterface.getNetworkInterfaces()))if(ni.getName().startsWith("wlan")&&ni.isUp())for(InterfaceAddress a:ni.getInterfaceAddresses())if(a.getAddress() instanceof Inet4Address)own=a.getAddress().getHostAddress();}catch(SocketException e){return null;}
   if(own==null)return null;
   final String base=own.substring(0,own.lastIndexOf('.')+1),self=own;
   java.util.concurrent.ExecutorService pool=java.util.concurrent.Executors.newFixedThreadPool(48);
   java.util.concurrent.ExecutorCompletionService<String> done=new java.util.concurrent.ExecutorCompletionService<>(pool);
   try{
    int n=0;for(int i=1;i<255;i++){final String ip=base+i;if(ip.equals(self))continue;n++;done.submit(()->isPs5(ip)?ip:null);}
    for(int i=0;i<n&&alive;i++){String ip=done.take().get();if(ip!=null)return ip;}
   }catch(Exception e){Log.w(TAG,"Network scan",e);}finally{pool.shutdownNow();}
   return null;
  }
  boolean isPs5(String ip){
   
   HttpURLConnection c=null;
   try{c=(HttpURLConnection)new URL("http://"+ip+":7520/config.json").openConnection();c.setConnectTimeout(400);c.setReadTimeout(1500);
    if(c.getResponseCode()!=200)return false;
    try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){byte[] b=new byte[2048];int n;while((n=in.read(b))!=-1){if(out.size()+n>65536)return false;out.write(b,0,n);}return new JSONObject(out.toString("UTF-8")).has("sps");}
   }catch(Exception e){return false;}finally{if(c!=null)c.disconnect();}
  }
  // Scans only after ~12 s of failed connections, at most every 30 s and off the reconnect threads, so it never delays a retry.
  void findPs5(Exception e){
   if(!unreachable(e)){offline.set(0);return;}
   if(offline.incrementAndGet()<12||SystemClock.elapsedRealtime()-lastScan<30000||!scanning.compareAndSet(false,true))return;
   Thread scan=new Thread(()->{
    try{
     if(SystemClock.elapsedRealtime()-lastRendered>5000)draw("Buscando la PS5","Explorando la red local...","Debe estar encendida y con QuestDirect cargado");
     String found=scanNetwork();
     if(found!=null&&!found.equals(hostOf())){baseUrl="http://"+found+":7520";getSharedPreferences("screen",0).edit().putString("host",found).apply();Log.i(TAG,"PS5 found at "+found);draw("PS5 encontrada",found,"Conectando...");}
     else if(found==null)Log.w(TAG,"PS5 not found on the local network");
    }finally{lastScan=SystemClock.elapsedRealtime();scanning.set(false);}
   },"QuestDirect-Scan");
   scan.setDaemon(true);scan.start();
  }
  void retry(){for(int i=0;i<10&&alive;i++)SystemClock.sleep(100);}
  void videoLoop(){
   Process.setThreadPriority(Process.THREAD_PRIORITY_DISPLAY);
   while(alive){
    MediaCodec codec=null;HttpURLConnection connection=null;Thread output=null;AtomicBoolean drain=new AtomicBoolean(true);AtomicReference<Exception> decodeError=new AtomicReference<>();boolean started=false;
    try{
     nativeVideoReady(false);
     JSONObject cfg=config();int w=cfg.getInt("width"),h=cfg.getInt("height");
     if(w!=1920||h!=1080)throw new IOException("Selecciona 1080p en el payload (actual "+w+"x"+h+")");
     MediaFormat format=MediaFormat.createVideoFormat("video/avc",w,h);
     format.setByteBuffer("csd-0",ByteBuffer.wrap(parameterSet(cfg.getString("sps"))));format.setByteBuffer("csd-1",ByteBuffer.wrap(parameterSet(cfg.getString("pps"))));
     format.setInteger(MediaFormat.KEY_MAX_INPUT_SIZE,2097152);format.setInteger(MediaFormat.KEY_PRIORITY,0);format.setInteger(MediaFormat.KEY_LOW_LATENCY,1);
     String decoder=null;
     for(MediaCodecInfo info:new MediaCodecList(MediaCodecList.REGULAR_CODECS).getCodecInfos()){
      if(info.isEncoder()||!info.isHardwareAccelerated())continue;
      try{if(info.getCapabilitiesForType("video/avc").isFormatSupported(format)){decoder=info.getName();break;}}catch(IllegalArgumentException ignored){}
     }
     if(decoder==null)throw new IOException("No hardware H.264 decoder available");
     connection=connect("/frames");
     codec=MediaCodec.createByCodecName(decoder);codec.configure(format,video,null,0);codec.start();started=true;
     Log.i(TAG,"Decoder="+decoder+" 1920x1080 low-latency requested");
     final MediaCodec current=codec;
     output=new Thread(()->{
      MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();long logged=SystemClock.elapsedRealtime();long before=decoded;
      try{while(alive&&drain.get()){
       int index=current.dequeueOutputBuffer(info,10000);
       if(index>=0){boolean render=alive&&drain.get()&&(info.flags&MediaCodec.BUFFER_FLAG_CODEC_CONFIG)==0;current.releaseOutputBuffer(index,render);if(render){decoded++;lastRendered=SystemClock.elapsedRealtime();nativeVideoReady(true);}}
       else if(index==MediaCodec.INFO_OUTPUT_FORMAT_CHANGED)Log.i(TAG,"Output "+current.getOutputFormat());
       long now=SystemClock.elapsedRealtime();if(now-logged>=3000){Log.i(TAG,"video fps="+((decoded-before)*1000.0/(now-logged))+" decoded="+decoded+" audioPackets="+audioPackets);before=decoded;logged=now;}
      }}catch(Exception e){decodeError.set(e);}
     },"QuestDirect-Decode");output.start();
     try(DataInputStream input=new DataInputStream(new BufferedInputStream(connection.getInputStream(),65536))){
      long previous=-1,unwrapped=0;byte[] packet=new byte[2097152];
      while(alive){
       if(decodeError.get()!=null)throw decodeError.get();
       int length=input.readInt();long pts=Integer.toUnsignedLong(input.readInt());
       if(length<=0||length>packet.length)throw new IOException("Invalid video frame length "+length);
       input.readFully(packet,0,length);
       if(previous<0)unwrapped=pts;else{long delta=(pts-previous)&0xffffffffL;if(delta>900000)throw new IOException("Video timestamp discontinuity");unwrapped+=delta;}previous=pts;
       int index=-1;long deadline=SystemClock.elapsedRealtime()+1000;
       while(alive&&index<0&&SystemClock.elapsedRealtime()<deadline){if(decodeError.get()!=null)throw decodeError.get();index=codec.dequeueInputBuffer(10000);}
       if(!alive)break;if(index<0)throw new IOException("Decoder input stalled");
       ByteBuffer buffer=codec.getInputBuffer(index);if(buffer==null||buffer.capacity()<length)throw new IOException("Decoder input capacity");buffer.clear();buffer.put(packet,0,length);codec.queueInputBuffer(index,0,length,unwrapped*1000000L/90000,0);
      }
     }
    }catch(Exception e){if(alive){Log.e(TAG,"Video reconnect",e);recordFailure("video",e);nativeVideoReady(false);draw("Reconectando video",friendly(e),"Comprueba que QuestDirect siga activo en PS5");findPs5(e);}}
    finally{lastRendered=0;close(connection);drain.set(false);join(output);if(codec!=null){if(started)try{codec.stop();}catch(Exception ignored){}codec.release();}nativeVideoReady(false);}
    if(alive)retry();
   }
  }
  void audioLoop(){
   Process.setThreadPriority(Process.THREAD_PRIORITY_AUDIO);
   while(alive){
    HttpURLConnection connection=null;AudioTrack track=null;
    try{
     JSONObject audio=config().optJSONObject("audio");if(audio==null||!audio.optString("codec").equals("pcm_f32le")||audio.optInt("channels")!=2||audio.optInt("rate")!=48000)throw new IOException("Expected stereo float PCM 48 kHz");
     int min=AudioTrack.getMinBufferSize(48000,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_FLOAT);if(min<0)throw new IOException("PCM float unsupported");
     track=new AudioTrack.Builder().setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MOVIE).build()).setAudioFormat(new AudioFormat.Builder().setSampleRate(48000).setEncoding(AudioFormat.ENCODING_PCM_FLOAT).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build()).setTransferMode(AudioTrack.MODE_STREAM).setBufferSizeInBytes(Math.max(min,2048*8)).setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY).build();
     if(track.getState()!=AudioTrack.STATE_INITIALIZED)throw new IOException("AudioTrack initialization failed");
     track.setVolume(volume);track.play();Log.i(TAG,"Audio started PCM float 48 kHz stereo; buffer="+track.getBufferSizeInFrames());
     connection=connect("/audio");
     try(DataInputStream input=new DataInputStream(new BufferedInputStream(connection.getInputStream(),16384))){
      byte[] bytes=new byte[65536];float[] samples=new float[16384];
      while(alive){int length=input.readInt();input.readInt();if(length<=0||length>bytes.length||length%8!=0)throw new IOException("Invalid audio block");input.readFully(bytes,0,length);
       FloatBuffer floats=ByteBuffer.wrap(bytes,0,length).order(ByteOrder.LITTLE_ENDIAN).asFloatBuffer();int count=length/4;floats.get(samples,0,count);
       for(int i=0;i<count;i++)samples[i]=Float.isFinite(samples[i])?Math.max(-1f,Math.min(1f,samples[i])):0f;
       track.setVolume(volume);
       int offset=0;while(alive&&offset<count){int written=track.write(samples,offset,count-offset,AudioTrack.WRITE_BLOCKING);if(written<=0)throw new IOException("Audio write "+written);offset+=written;}audioPackets++;
      }
     }
    }catch(Exception e){if(alive){Log.e(TAG,"Audio reconnect",e);recordFailure("audio",e);findPs5(e);}}
    finally{close(connection);if(track!=null){try{track.pause();track.flush();}catch(Exception ignored){}track.release();}}
    if(alive)retry();
   }
  }
 }
 static byte[] parameterSet(String hex)throws IOException{
  if(hex.length()==0||hex.length()%2!=0||hex.length()>8192)throw new IOException("Invalid SPS/PPS");
  byte[] result=new byte[4+hex.length()/2];result[3]=1;
  for(int i=0;i<hex.length();i+=2){int a=Character.digit(hex.charAt(i),16),b=Character.digit(hex.charAt(i+1),16);if(a<0||b<0)throw new IOException("Invalid SPS/PPS hex");result[4+i/2]=(byte)((a<<4)|b);}return result;
 }
}
