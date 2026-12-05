package com.questdirect.app;

import android.graphics.*;
import java.util.Locale;

/** Console-inspired UI, drawn only when settings or selection change. */
final class MenuPainter {
 static Bitmap nebula,cinema;
 static Bitmap loadNebula(android.content.Context context){if(nebula==null){try(java.io.InputStream input=context.getAssets().open("nebula-v1.png");java.io.InputStream room=context.getAssets().open("cinema-preview.png")){nebula=BitmapFactory.decodeStream(input);cinema=BitmapFactory.decodeStream(room);if(nebula==null||cinema==null)throw new IllegalStateException("Cannot decode environment previews");}catch(java.io.IOException e){throw new IllegalStateException("Cannot load environment textures",e);}}return nebula;}
 static final int BLUE=Color.rgb(109,172,255),TEXT=Color.rgb(225,230,240);
 static void text(Canvas c,Paint p,String value,float x,float y,float size,int color){p.setShader(null);p.setStyle(Paint.Style.FILL);p.setColor(color);p.setTextSize(size);c.drawText(value,x,y,p);}
 static void panel(Canvas c,Paint p,float l,float t,float r,float b,int color,float radius){p.setShader(null);p.setStyle(Paint.Style.FILL);p.setColor(color);c.drawRoundRect(l,t,r,b,radius,radius,p);}
 static String number(float n){return String.format(Locale.US,"%.1f m",n);}
 static int light(float hue){return Color.HSVToColor(new float[]{hue*360,.7f,1});}
 static void preview(Canvas c,Paint p,int environment,float intensity,float hue,float l,float t,float r,float b){
  c.save();c.clipRect(l,t,r,b);float w=r-l,h=b-t;
  p.setShader(new LinearGradient(l,t,r,b,environment==1?Color.rgb(10,12,30):Color.rgb(19,24,33),Color.BLACK,Shader.TileMode.CLAMP));c.drawRect(l,t,r,b,p);p.setShader(null);
  if(environment==0&&cinema!=null){p.setFilterBitmap(true);c.drawBitmap(cinema,null,new RectF(l,t,r,b),p);}
  if(environment==1&&nebula!=null){p.setAlpha(220);p.setFilterBitmap(true);c.drawBitmap(nebula,null,new RectF(l,t,r,b),p);p.setAlpha(255);}
  if(environment!=2){int glow=light(hue);p.setShader(new RadialGradient(l+w*.5f,t+h*.44f,w*.55f,Color.argb((int)(intensity*150),Color.red(glow),Color.green(glow),Color.blue(glow)),Color.TRANSPARENT,Shader.TileMode.CLAMP));c.drawRect(l,t,r,b,p);p.setShader(null);}
  panel(c,p,l+w*.16f,t+h*.22f,l+w*.84f,t+h*.60f,Color.rgb(92,105,125),3);
  p.setShader(new LinearGradient(l,t,r,b,Color.rgb(29,48,78),Color.rgb(8,15,28),Shader.TileMode.CLAMP));c.drawRect(l+w*.17f,t+h*.23f,l+w*.83f,t+h*.59f,p);p.setShader(null);
  text(c,p,"TU PANTALLA",l+w*.30f,t+h*.44f,14,TEXT);c.restore();
 }
 static void draw(Canvas c,int selected,float width,float distance,float height,float curve,float volume,float environment,float intensity,float mode,float hue){
  c.drawColor(Color.TRANSPARENT,PorterDuff.Mode.CLEAR);Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));
  p.setShader(new LinearGradient(0,0,1024,640,new int[]{Color.argb(247,24,31,45),Color.argb(240,9,13,22)},null,Shader.TileMode.CLAMP));c.drawRoundRect(8,8,1016,632,26,26,p);p.setShader(null);
  text(c,p,"QUESTDIRECT · 0.3.1",40,47,17,BLUE);text(c,p,"Centro de control",40,91,36,Color.WHITE);
  text(c,p,"Pantalla  /  Ambiente  /  Sistema",40,122,18,Color.rgb(155,164,183));
  panel(c,p,813,37,980,73,Color.argb(35,120,165,240),18);text(c,p,"DUALSENSE",837,61,17,TEXT);
  String[] names={"Tamaño","Distancia","Altura","Curvatura","Volumen","Ambiente","Intensidad de luz","Iluminación","Color fijo","Restablecer posición","Volver al juego"};
  String[] environments={"Cine oscuro","Espacio","Vacío"};
  String[] values={number(width),number(distance),String.format(Locale.US,"%+.2f m",height),Math.round(curve*100)+" %",Math.round(volume*100)+" %",environments[(int)environment],Math.round(intensity*100)+" %",mode<.5f?"Dinámica":"Fija",Math.round(hue*360)+"°","Centrar mirada",""};
  int first=Math.max(0,Math.min(4,selected-3));
  for(int row=0;row<7;row++){int i=first+row;float y=155+row*55;boolean active=i==selected;
   if(active){panel(c,p,31,y-3,640,y+47,Color.argb(40,120,175,255),14);panel(c,p,35,y,636,y+44,Color.rgb(236,241,250),11);}
   int color=active?Color.rgb(17,24,37):TEXT;
   text(c,p,names[i],54,y+29,25,color);p.setTextAlign(Paint.Align.RIGHT);text(c,p,values[i],i<9?594:615,y+29,21,active?Color.rgb(41,57,79):Color.rgb(160,177,200));p.setTextAlign(Paint.Align.LEFT);
   if(active&&i<9)text(c,p,"‹  ›",598,y+29,19,Color.rgb(50,74,108));
  }
  panel(c,p,650,155,653,529,Color.argb(35,255,255,255),2);float thumb=374*7f/11;panel(c,p,650,155+first*34,653,155+first*34+thumb,Color.argb(180,160,185,225),2);
  preview(c,p,(int)environment,intensity,mode<.5f?.60f:hue,682,157,982,368);
  text(c,p,environments[(int)environment],682,410,28,Color.WHITE);text(c,p,"VISTA PREVIA",682,437,15,BLUE);
  String[] help=selected==8?new String[]{"Se aplica en luz fija.","Izquierda / derecha: color."}:selected==9?new String[]{"Mira hacia el centro.","X restaura altura y distancia."}:selected==7?new String[]{"Dinámica: colores del juego.","Fija: elige tu propio color."}:new String[]{"Los cambios se guardan", "automáticamente."};
  text(c,p,help[0],682,478,18,TEXT);text(c,p,help[1],682,505,18,TEXT);
  text(c,p,(selected+1)+" / 11",42,562,16,Color.rgb(150,162,183));
  p.setColor(Color.argb(30,255,255,255));c.drawRect(40,577,984,578,p);
  text(c,p,"↑ ↓  Elegir     ‹ ›  Ajustar",42,612,20,TEXT);text(c,p,"×  Aceptar      ○  Volver al juego",650,612,20,TEXT);
 }
}
