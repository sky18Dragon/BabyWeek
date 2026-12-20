R"HTML(<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="data:,"><title>BabyWeek · Wi-Fi</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#f4f5ef;color:#1f2924;font:16px/1.6 system-ui,sans-serif}
main{max-width:440px;margin:5vh auto;padding:26px}b{letter-spacing:2px;font-size:14px}h1{font-size:28px;margin:18px 0 4px}
p{margin:0 0 22px;color:#506156}label{display:block;margin:16px 0 4px;font-weight:600}
input,select,button{display:block;font:inherit;width:100%;padding:12px;border:1px solid #9ca89f;border-radius:10px;background:white;color:inherit}
a{color:#21573d;text-underline-offset:4px}nav{display:flex;justify-content:space-between;margin:10px 0 18px;font-size:15px}button{background:#214d3b;color:white;font-weight:600;margin:24px 0 12px;border:0}small{display:block;color:#526156}
</style><main><b>BabyWeek</b><h1>连接家庭 Wi-Fi</h1>
<p>选择 2.4 GHz 网络。设备每天自动校时，断网时继续走时。</p>
<form action="/join" method="post" autocomplete="off">
<label for="s">家庭 Wi-Fi</label>
<!--NETWORKS-->
<label for="p">网络密码 · Password</label>
<input id="p" type="password" name="password" placeholder="输入所选网络的密码" autocomplete="new-password" required minlength="8" maxlength="63">
<label for="z">本地时区 · UTC</label>
<select id="z" name="offset"><option value="480">UTC+08:00 北京 / 新加坡</option></select>
<script>
const z=document.getElementById('z');
for(let m=-720;m<=840;m+=15){
 if(m===480)continue;
 const a=Math.abs(m),pad=n=>String(n).padStart(2,'0');
 z.add(new Option('UTC'+(m<0?'-':'+')+pad(Math.floor(a/60))+':'+pad(a%60),m));
}
</script>
<small>固定时差，不会自动切换夏令时。</small>
<button>连接并校时 · Connect</button>
<small>提交后临时热点会关闭，请在设备屏幕查看结果。</small>
<input type="hidden" name="token" value=")HTML"
