#include <cassert>
#include <fstream>
#include <iostream>

#include "MiniMat.h"
using namespace mm;
int main(int argc, char** argv) {
  Engine e;
  e.output = [](const std::string& s) { std::cout << s; };
  e.readFile = [](const std::string& name) {
    std::ifstream f("data/" + name);
    return std::string(std::istreambuf_iterator<char>(f), {});
  };
  try {
    e.run(
        "A=[1 2;3 4]; B=A*A; assert(B(2,2)==22); assert(A(1,end)==2); A(:,2)=[8;9]; "
        "assert(A(2,2)==9); v=[1 -2 3]; assert(v(2)==-2); assert(-2^2==-4); assert(2^3^2==512); "
        "z=3+4j; assert(abs(z)==5); assert(z'==3-4j); assert(sum([1 2 3])==6); assert(mean([1 2;3 "
        "4],2)==[1.5;3.5]);");
    e.run(
        "s=0; for k=1:10; if k==3; continue; elseif k==8; break; else; s=s+k; end; end; "
        "assert(s==25); n=0; while n<3; n=n+1; end; assert(n==3);");
    e.run(
        "x=[1 2 3 4]; y=ifft(fft(x)); assert(max(abs(y-x))<0.0001); assert(conv([1 2],[1 1])==[1 3 "
        "2]); assert(filter([1 1]/2,1,[1 2 3])==[0.5 1.5 2.5]); "
        "assert(bin2dec(dec2bin(93,8))==93); bits=dec2bin(93,8)-'0'; assert(sum(bits)==5); "
        "assert(upper('abc')=='ABC'); assert([ 'a' num2str(3)]=='a3');");
    e.run(
        "A=[3 1;1 2]; b=[9;8]; x=A\\b; assert(max(abs(x-[2;3]))<0.0001); "
        "assert(max(max(abs(A/A-eye(2))))<0.0001); assert(A^0==eye(2)); t=0:0.05:3; sys=tf(1,[1 "
        "1]); [y,tout]=step(sys,t); assert(abs(y(end)-(1-exp(-3)))<0.0001);");
    e.run(
        "assert((0&&missing(1))==0); assert(1||missing(1)); assert(0&&1/0||1); assert(strcat('abc "
        "',' def ')== 'abc def');");
    e.run(
        "assert(0^0==1); assert(3^2==9); assert(10^2==100); assert([0 2 -2].^0==[1 1 1]); "
        "assert(abs(sqrt(-1)-j)<0.0001); assert(filter(1,[1 -0.5],[1 0 0])==[1 0.5 0.25]); A=[1 "
        "2;3 4]; assert(A^2==A*A); assert(A(:)==[1;3;2;4]); figure; plot(1:3); hold on; plot(1:3); "
        "hold off; plot(1:3); "
        "grid on;");
    assert(e.plot.curves.size() == 1);
    assert(e.plot.grid);
    e.run("clf;");
    assert(!e.plot.hasData());
    for (int i = 1; i < argc; ++i) {
      std::ifstream f(argv[i]);
      std::string s(std::istreambuf_iterator<char>(f), {});
      e.run(s, true);
      std::cout << "PASS " << argv[i] << "\n";
    }
    std::cout << "ALL TESTS PASSED\n";
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << "\n";
    return 1;
  }
}
