# 中文文字绘制回归测试

图集是引擎存放已绘制字形的纹理。随着出现的汉字越来越多，文字控件会需要更多页。Cocos2d-x 4.0 在扩容时复制了持有绘制缓冲的对象，旧对象释放后，新对象可能继续访问原来的缓冲。现在先清空旧命令，再按页数重新建立命令。另外，遇到空页只跳过这一页，继续检查后面的页。

## 在 Windows 下复测

请在独立测试副本中操作，保留正式客户端入口。沿用客户端的 Release 构建参数，在 Classes/app/app_delegate.cc 顶部引入 "ui/ui_helpers.h" 和 <fstream>。将启动主菜单的 director->runWithScene 那一行临时替换为以下代码。运行时将工作目录设为含 Resources 的客户端目录。

~~~cpp
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  auto scene = cocos2d::Scene::create();
  auto label = deckbuilder::MakeLabel("墨渊", 30.0f);
  label->setPosition(640,360);
  scene->addChild(label);
  director->runWithScene(scene);
  director->getEventDispatcher()->addCustomEventListener(cocos2d::Director::EVENT_AFTER_DRAW,[label,director](cocos2d::EventCustom*) {
    static std::ofstream output("atlas-test.log");
    static int n=0;
    output << "drawn " << n << std::endl;
    if (n>=130) { if(n==130) director->end(); n++; return; }
    std::string line="墨渊";
    for (int i=0;i!=48;++i) {
      unsigned ch=0x4e00 + n*48+i;
      line+=char(0xe0|(ch>>12));line+=char(0x80|((ch>>6)&63));line+=char(0x80|(ch&63));
    }
    label->setString(line);n++;
  });
~~~

同一个控件保留「墨渊」两个字，每帧增加 48 个此前没用过的汉字，共切换 130 次。检查工作目录下的 atlas-test.log。正常情况应记录到 drawn 130，程序自动结束并返回 0。日志只证明绘制循环走完，字形是否缺失需另行目视确认。

在同一台 Windows 电脑上，修订前最后一条记录为 drawn 1，进程返回 0xC0000005。启用 [LabelAtlas.cmake](../cmake/LabelAtlas.cmake) 后，最后一条记录为 drawn 130，进程返回 0。独立测试程序不随游戏发行。
