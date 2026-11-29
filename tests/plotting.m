clear; figure;
x=0:0.1:1;
subplot(2,2,1); plot(x,x,'r-o'); title('Linear'); legend('x');
subplot(2,2,2); stem(x,x.^2); title('Squared');
subplot(2,2,3:4); plot(x,sin(x),x,cos(x)); grid on;
xlabel('Time'); ylabel('Value'); title('Trigonometry'); legend('sin','cos');
subplot(2,2,1); hold on; plot(x,1-x,'g-');
