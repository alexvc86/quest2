package com.questdirect.app;

import android.app.Instrumentation;
import android.app.Activity;
import android.os.Bundle;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import java.io.File;
import java.io.FileOutputStream;

/** Device Canvas snapshots without adding any menu/input bypass to the shipped app. */
public final class VisualChecks extends Instrumentation {
 @Override public void onCreate(Bundle args){super.onCreate(args);start();}
 @Override public void onStart(){
  Bundle result=new Bundle();
  try{
   MenuPainter.loadNebula(getTargetContext());
   File dir=new File(getTargetContext().getExternalFilesDir(null),"menu-review");if(!dir.exists()&&!dir.mkdirs())throw new Exception("Cannot create snapshot directory");
   Bitmap bitmap=Bitmap.createBitmap(1024,640,Bitmap.Config.ARGB_8888);
   for(int environment=0;environment<3;environment++)for(int selection=0;selection<11;selection++){
    MenuPainter.draw(new Canvas(bitmap),selection,6.4f,6f,.2f,.85f,.7f,environment,.65f,0,.6f);
    File file=new File(dir,"menu-"+environment+"-"+selection+".png");
    try(FileOutputStream output=new FileOutputStream(file)){if(!bitmap.compress(Bitmap.CompressFormat.PNG,100,output))throw new Exception("PNG failed");}
   }
   bitmap.recycle();result.putString("stream","PASS: rendered 33 device Canvas snapshots: "+dir);finish(Activity.RESULT_OK,result);
  }catch(Exception e){result.putString("stream","FAIL: "+e);finish(Activity.RESULT_CANCELED,result);}
 }
}
