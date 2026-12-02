import { Component, createRef } from 'react'
import { LogicBlocks } from './LogicBlocks';
import './App.css'

class App extends Component {
  private readonly lb = new LogicBlocks();
  private readonly canvasRef = createRef<HTMLCanvasElement>()

  async componentDidMount(): Promise<void> {
    const canvas = this.canvasRef.current;
    if (!canvas) return;

    await this.lb.initialize(canvas);
  }

  componentWillUnmount(): void {
    this.lb.dispose();
  }

  render() {
    return <canvas id="canvas" ref={this.canvasRef}></canvas>
  }
}

export default App
